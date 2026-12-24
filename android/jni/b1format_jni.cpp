// JNI-Brücke zwischen b1format.B1Format (Java/Kotlin) und der C++-Bibliothek.
#include <jni.h>

#include <new>
#include <string>
#include <utility>
#include <vector>

#include "b1format/schnittstelle.hpp"
#include "zeichen.hpp"

using namespace b1format;

namespace {

// Eine Java-Ausnahme ist bereits gesetzt; der C++-Aufruf wird nur noch abgebaut.
struct JavaAusnahme {};

void pruefe(JNIEnv* env) {
    if (env->ExceptionCheck()) throw JavaAusnahme{};
}

// Lokale Referenz mit Freigabe, damit große Tabellen die JNI-Grenze nicht überschreiten.
template <class T>
class Lokal {
public:
    Lokal(JNIEnv* env, jobject o) : env_(env), o_(static_cast<T>(o)) {}
    ~Lokal() { if (o_) env_->DeleteLocalRef(o_); }
    Lokal(const Lokal&) = delete;
    Lokal& operator=(const Lokal&) = delete;
    T get() const { return o_; }
    T abgeben() { return std::exchange(o_, nullptr); }

private:
    JNIEnv* env_;
    T o_;
};

// NewStringUTF nutzt ein abgewandeltes UTF-8, daher der Weg über UTF-16.
jstring nachJava(JNIEnv* env, const std::string& s) {
    std::vector<jchar> u;
    u.reserve(s.size() + 1);
    std::size_t pos = 0;
    char32_t z;
    while (pos < s.size()) {
        if (!naechstesZeichen(s, pos, z)) { z = 0xFFFD; ++pos; }
        if (z < 0x10000) {
            u.push_back(static_cast<jchar>(z));
        } else {
            z -= 0x10000;
            u.push_back(static_cast<jchar>(0xD800 + (z >> 10)));
            u.push_back(static_cast<jchar>(0xDC00 + (z & 0x3FF)));
        }
    }
    const jsize laenge = static_cast<jsize>(u.size());
    u.push_back(0);
    jstring j = env->NewString(u.data(), laenge);
    pruefe(env);
    return j;
}

std::string nachCpp(JNIEnv* env, jstring j) {
    if (!j) throw Fehler("DATEN", "Ein Wert ist null; leere Werte bitte als leeren Text übergeben");
    const jsize n = env->GetStringLength(j);
    std::vector<jchar> u(static_cast<std::size_t>(n) + 1);
    env->GetStringRegion(j, 0, n, u.data());
    pruefe(env);
    std::string s;
    s.reserve(static_cast<std::size_t>(n));
    for (jsize i = 0; i < n; ++i) {
        char32_t z = u[i];
        if (z >= 0xD800 && z <= 0xDFFF) {
            if (z > 0xDBFF || i + 1 >= n || u[i + 1] < 0xDC00 || u[i + 1] > 0xDFFF)
                throw Fehler("FB-01", "Ein Text enthält ungültiges UTF-16");
            z = 0x10000 + ((z - 0xD800) << 10) + (u[++i] - 0xDC00);
        }
        anhaengen(s, z);
    }
    return s;
}

std::string bytes(JNIEnv* env, jbyteArray a) {
    if (!a) throw Fehler("DATEN", "Es wurden keine Daten übergeben");
    const jsize n = env->GetArrayLength(a);
    std::string s(static_cast<std::size_t>(n), '\0');
    if (n > 0) env->GetByteArrayRegion(a, 0, n, reinterpret_cast<jbyte*>(&s[0]));
    pruefe(env);
    return s;
}

jobjectArray neuesFeld(JNIEnv* env, std::size_t n, const char* klasse) {
    if (n > 0x7FFFFFFF) throw std::bad_alloc();
    Lokal<jclass> k(env, env->FindClass(klasse));
    pruefe(env);
    jobjectArray a = env->NewObjectArray(static_cast<jsize>(n), k.get(), nullptr);
    pruefe(env);
    return a;
}

void setze(JNIEnv* env, jobjectArray a, std::size_t i, jobject o) {
    Lokal<jobject> ref(env, o);
    env->SetObjectArrayElement(a, static_cast<jsize>(i), o);
    pruefe(env);
}

jobjectArray textfeld(JNIEnv* env, const std::vector<std::string>& v) {
    Lokal<jobjectArray> a(env, neuesFeld(env, v.size(), "java/lang/String"));
    for (std::size_t i = 0; i < v.size(); ++i) setze(env, a.get(), i, nachJava(env, v[i]));
    return a.abgeben();
}

std::vector<std::string> textfeld(JNIEnv* env, jobjectArray a) {
    if (!a) throw Fehler("DATEN", "Eine Liste ist null");
    std::vector<std::string> v;
    const jsize n = env->GetArrayLength(a);
    v.reserve(static_cast<std::size_t>(n));
    for (jsize i = 0; i < n; ++i) {
        Lokal<jstring> s(env, env->GetObjectArrayElement(a, i));
        pruefe(env);
        v.push_back(nachCpp(env, s.get()));
    }
    return v;
}

// {freitext, ersteller, zeitstempel int[6], namen, felder, saetze, warnungen}
jobjectArray nachJava(JNIEnv* env, const Datei& d, const std::vector<std::string>& warnungen) {
    const std::size_t n = d.tabellen.size();
    Lokal<jobjectArray> namen(env, neuesFeld(env, n, "java/lang/String"));
    Lokal<jobjectArray> felder(env, neuesFeld(env, n, "[Ljava/lang/String;"));
    Lokal<jobjectArray> saetze(env, neuesFeld(env, n, "[[Ljava/lang/String;"));
    for (std::size_t t = 0; t < n; ++t) {
        const auto& tab = d.tabellen[t];
        setze(env, namen.get(), t, nachJava(env, tab.name));
        setze(env, felder.get(), t, textfeld(env, tab.felder));
        Lokal<jobjectArray> zeilen(env, neuesFeld(env, tab.saetze.size(), "[Ljava/lang/String;"));
        for (std::size_t s = 0; s < tab.saetze.size(); ++s)
            setze(env, zeilen.get(), s, textfeld(env, tab.saetze[s]));
        setze(env, saetze.get(), t, zeilen.abgeben());
    }
    const auto& z = d.zeitstempel;
    const jint zeit[6] = {z.jahr, z.monat, z.tag, z.stunde, z.minute, z.sekunde};
    Lokal<jintArray> jzeit(env, env->NewIntArray(6));
    pruefe(env);
    env->SetIntArrayRegion(jzeit.get(), 0, 6, zeit);

    Lokal<jobjectArray> aus(env, neuesFeld(env, 7, "java/lang/Object"));
    setze(env, aus.get(), 0, nachJava(env, d.freitext));
    setze(env, aus.get(), 1, nachJava(env, d.ersteller));
    setze(env, aus.get(), 2, jzeit.abgeben());
    setze(env, aus.get(), 3, namen.abgeben());
    setze(env, aus.get(), 4, felder.abgeben());
    setze(env, aus.get(), 5, saetze.abgeben());
    setze(env, aus.get(), 6, textfeld(env, warnungen));
    return aus.abgeben();
}

void wirf(JNIEnv* env, const std::string& regel, const std::string& text) {
    jclass k = env->FindClass("b1format/B1Ausnahme");
    if (!k) return;
    jmethodID m = env->GetMethodID(k, "<init>", "(Ljava/lang/String;Ljava/lang/String;)V");
    if (!m) return;
    jstring r = nachJava(env, regel);
    jstring t = nachJava(env, text);
    auto a = static_cast<jthrowable>(env->NewObject(k, m, r, t));
    if (a) env->Throw(a);
}

// Keine C++-Ausnahme darf die JNI-Grenze überschreiten.
template <class F>
auto geschuetzt(JNIEnv* env, F f) -> decltype(f()) {
    try {
        try {
            return f();
        } catch (const Fehler& e) {
            wirf(env, e.regel(), e.what());
        } catch (const std::bad_alloc&) {
            wirf(env, "SPEICHER", "Nicht genügend Speicher");
        } catch (const std::exception& e) {
            wirf(env, "INTERN", e.what());
        }
    } catch (const JavaAusnahme&) {
    } catch (...) {
    }
    return nullptr;
}

}  // namespace

extern "C" {

JNIEXPORT jobjectArray JNICALL Java_b1format_B1Format_nativExcelLesen(
    JNIEnv* env, jclass, jbyteArray xlsx, jstring freitext, jstring ersteller, jboolean versteckte) {
    return geschuetzt(env, [&] {
        ExcelOptionen opt;
        opt.versteckteBlaetter = versteckte == JNI_TRUE;
        ExcelQuelle quelle(bytes(env, xlsx), nachCpp(env, freitext), nachCpp(env, ersteller), opt);
        const Datei d = quelle.lesen();
        return nachJava(env, d, quelle.warnungen());
    });
}

JNIEXPORT jobjectArray JNICALL Java_b1format_B1Format_nativTxtLesen(JNIEnv* env, jclass,
                                                                    jbyteArray txt) {
    return geschuetzt(env, [&] { return nachJava(env, lesen(bytes(env, txt)), {}); });
}

JNIEXPORT jbyteArray JNICALL Java_b1format_B1Format_nativTxtSchreiben(
    JNIEnv* env, jclass, jstring freitext, jstring ersteller, jintArray zeit, jobjectArray namen,
    jobjectArray felder, jobjectArray saetze) {
    return geschuetzt(env, [&] {
        Datei d;
        d.freitext = nachCpp(env, freitext);
        d.ersteller = nachCpp(env, ersteller);
        jint z[6];
        env->GetIntArrayRegion(zeit, 0, 6, z);
        pruefe(env);
        d.zeitstempel = {z[0], z[1], z[2], z[3], z[4], z[5]};
        auto alleNamen = textfeld(env, namen);
        for (std::size_t t = 0; t < alleNamen.size(); ++t) {
            Tabelle tab;
            tab.name = std::move(alleNamen[t]);
            Lokal<jobjectArray> f(env, env->GetObjectArrayElement(felder, static_cast<jsize>(t)));
            pruefe(env);
            tab.felder = textfeld(env, f.get());
            Lokal<jobjectArray> zeilen(env, env->GetObjectArrayElement(saetze, static_cast<jsize>(t)));
            pruefe(env);
            const jsize n = env->GetArrayLength(zeilen.get());
            tab.saetze.reserve(static_cast<std::size_t>(n));
            for (jsize i = 0; i < n; ++i) {
                Lokal<jobjectArray> zeile(env, env->GetObjectArrayElement(zeilen.get(), i));
                pruefe(env);
                tab.saetze.push_back(textfeld(env, zeile.get()));
            }
            d.tabellen.push_back(std::move(tab));
        }
        const std::string s = schreiben(d);
        if (s.size() > 0x7FFFFFFF) throw Fehler("DATEN", "Die Datei ist zu groß");
        jbyteArray aus = env->NewByteArray(static_cast<jsize>(s.size()));
        pruefe(env);
        env->SetByteArrayRegion(aus, 0, static_cast<jsize>(s.size()),
                                reinterpret_cast<const jbyte*>(s.data()));
        return aus;
    });
}

}  // extern "C"
