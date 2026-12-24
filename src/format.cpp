#include "b1format/format.hpp"

#include <array>
#include <chrono>
#include <cstdio>

#include "kalender.hpp"
#include "zeichen.hpp"

namespace b1format {
namespace {

constexpr char kFeldende = '|';
constexpr char kSatzende = '~';
constexpr char kFooterbegin = '^';
constexpr std::string_view kKennung = "(b1)|";
constexpr std::string_view kVersion = "1";
constexpr std::size_t kLaengeFooter = 23;  // ^ + 8 + 14

void pruefeZeichen(std::string_view text, const char* regel, const std::string& ort) {
    const std::string grund = unzulaessigesZeichen(text);
    if (!grund.empty()) throw Fehler(regel, ort + ": " + grund);
}

// Ersatzschreibweise nach ANF-116.
void schreibeText(std::string& ziel, std::string_view text) {
    for (char c : text) {
        switch (c) {
            case '\\': ziel += "\\\\"; break;
            case kFeldende: ziel += "\\p"; break;
            case kSatzende: ziel += "\\t"; break;
            case kFooterbegin: ziel += "\\f"; break;
            default: ziel += c;
        }
    }
}

std::string leseText(std::string_view roh, const std::string& ort) {
    std::string text;
    text.reserve(roh.size());
    for (std::size_t i = 0; i < roh.size(); ++i) {
        if (roh[i] == kFeldende)  // im Freitext; sonst wurde daran bereits zerlegt
            throw Fehler("ANF-061", ort + ": Feldende ohne Ersatzschreibweise");
        if (roh[i] != '\\') {
            text += roh[i];
            continue;
        }
        const char folge = ++i < roh.size() ? roh[i] : '\0';
        switch (folge) {
            case '\\': text += '\\'; break;
            case 'p': text += kFeldende; break;
            case 't': text += kSatzende; break;
            case 'f': text += kFooterbegin; break;
            default: throw Fehler("GR-30", ort + ": ungültige Ersatzschreibweise");
        }
    }
    pruefeZeichen(text, "GR-21", ort);
    return text;
}

// Dezimalzahl ohne Vorzeichen und ohne führende Nullen (ANF-041).
std::size_t leseAnzahl(std::string_view roh, const std::string& ort) {
    std::size_t wert = 0;
    bool ok = !roh.empty() && (roh.size() == 1 || roh[0] != '0');
    for (char c : roh) {
        if (!ok) break;
        const auto ziffer = static_cast<std::size_t>(c - '0');
        ok = c >= '0' && c <= '9' && wert <= (SIZE_MAX - ziffer) / 10;
        if (ok) wert = wert * 10 + ziffer;
    }
    if (!ok) throw Fehler("GR-11", ort + " ist keine gültige Dezimalzahl");
    return wert;
}

std::vector<std::string_view> zerlege(std::string_view text) {
    std::vector<std::string_view> teile;
    std::size_t start = 0;
    for (;;) {
        const std::size_t ende = text.find(kFeldende, start);
        if (ende == std::string_view::npos) break;
        teile.push_back(text.substr(start, ende - start));
        start = ende + 1;
    }
    teile.push_back(text.substr(start));
    return teile;
}

// Liest bis zum nächsten Satzende. Footerbegin darf vorher nicht vorkommen.
std::string_view bisSatzende(std::string_view t, std::size_t& pos, const char* regel,
                             const std::string& ort) {
    const std::size_t ende = t.find_first_of("~^", pos);
    if (ende == std::string_view::npos || t[ende] != kSatzende)
        throw Fehler(regel, ort + ": Satzende fehlt");
    const auto teil = t.substr(pos, ende - pos);
    pos = ende + 1;
    return teil;
}

std::string crcText(std::string_view daten) {
    char puffer[9];
    std::snprintf(puffer, sizeof puffer, "%08lX", static_cast<unsigned long>(crc32(daten)));
    return puffer;
}

Zeitstempel leseZeitstempel(std::string_view t) {
    for (char c : t)
        if (c < '0' || c > '9') throw Fehler("GR-19", "Zeitstempel enthält nicht nur Ziffern");
    const auto zahl = [&](std::size_t pos, std::size_t laenge) {
        int wert = 0;
        for (std::size_t i = pos; i < pos + laenge; ++i) wert = wert * 10 + (t[i] - '0');
        return wert;
    };
    Zeitstempel z;
    z.sekunde = zahl(0, 2);
    z.tag = zahl(2, 2);
    z.stunde = zahl(4, 2);
    z.jahr = zahl(6, 4);
    z.minute = zahl(10, 2);
    z.monat = zahl(12, 2);
    if (z.monat < 1 || z.monat > 12) throw Fehler("GR-24", "Monat im Zeitstempel ist ungültig");
    if (z.tag < 1 || z.tag > tageImMonat(z.jahr, z.monat))
        throw Fehler("GR-25", "Tag im Zeitstempel ist ungültig");
    if (z.stunde > 23) throw Fehler("GR-26", "Stunde im Zeitstempel ist ungültig");
    if (z.minute > 59) throw Fehler("GR-27", "Minute im Zeitstempel ist ungültig");
    if (z.sekunde > 59) throw Fehler("GR-28", "Sekunde im Zeitstempel ist ungültig");
    return z;
}

}  // namespace

std::uint32_t crc32(std::string_view daten) {
    static const auto tabelle = [] {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t c = 0xFFFFFFFFu;
    for (char b : daten) c = tabelle[(c ^ static_cast<unsigned char>(b)) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

Zeitstempel Zeitstempel::jetzt() {
    const auto s = std::chrono::duration_cast<std::chrono::seconds>(
                       std::chrono::system_clock::now().time_since_epoch())
                       .count();
    const long long tage = s / 86400;
    const int rest = static_cast<int>(s % 86400);
    const Datum d = datumAusTagen(tage);
    return {d.jahr, d.monat, d.tag, rest / 3600, rest / 60 % 60, rest % 60};
}

bool Zeitstempel::gueltig() const {
    return jahr >= 0 && jahr <= 9999 && monat >= 1 && monat <= 12 && tag >= 1 &&
           tag <= tageImMonat(jahr, monat) && stunde >= 0 && stunde <= 23 && minute >= 0 &&
           minute <= 59 && sekunde >= 0 && sekunde <= 59;
}

std::string Zeitstempel::lesbar() const {
    char p[96];
    std::snprintf(p, sizeof p, "%02d.%02d.%04d %02d:%02d:%02d UTC", tag, monat, jahr, stunde,
                  minute, sekunde);
    return p;
}

std::string schreiben(const Datei& d) {
    if (d.tabellen.empty()) throw Fehler("FB-02", "Es ist keine Tabelle vorhanden");
    if (!d.zeitstempel.gueltig()) throw Fehler("FB-04", "Der Zeitstempel ist ungültig");

    std::string aus;
    aus += kKennung;
    aus += kVersion;
    aus += kSatzende;

    pruefeZeichen(d.freitext, "FB-01", "Freitext");
    const std::size_t vorher = aus.size();
    schreibeText(aus, d.freitext);
    if (aus.size() - vorher > kMaxFreitext)
        throw Fehler("ANF-016", "Der Freitext ist länger als 512 Bytes");
    aus += kSatzende;

    if (d.ersteller.size() > kLaengeErsteller)
        throw Fehler("ANF-022", "Die Kennung des Erstellers ist länger als 128 Bytes");
    if (!gueltigesUtf8(d.ersteller))
        throw Fehler("ANF-026", "Die Kennung des Erstellers ist kein gültiges UTF-8");
    aus += d.ersteller;
    aus.append(kLaengeErsteller - d.ersteller.size(), ' ');

    for (const auto& t : d.tabellen) {
        const std::string ort = "Tabelle \"" + t.name + "\"";
        if (t.name.empty()) throw Fehler("GR-07", "Eine Tabelle hat keinen Namen");
        if (t.felder.empty()) throw Fehler("ANF-052", ort + " hat keine Felder");
        pruefeZeichen(t.name, "FB-01", ort);
        schreibeText(aus, t.name);
        aus += kFeldende;
        for (const auto& f : t.felder) {
            pruefeZeichen(f, "FB-01", ort + ", Feldname \"" + f + "\"");
            schreibeText(aus, f);
            aus += kFeldende;
        }
        aus += std::to_string(t.felder.size());
        aus += kFeldende;
        aus += std::to_string(t.saetze.size());
        aus += kSatzende;

        for (std::size_t s = 0; s < t.saetze.size(); ++s) {
            const auto& satz = t.saetze[s];
            if (satz.size() != t.felder.size())
                throw Fehler("GR-12", ort + ", Satz " + std::to_string(s + 1) + ": " +
                                          std::to_string(satz.size()) + " Werte statt " +
                                          std::to_string(t.felder.size()));
            for (std::size_t f = 0; f < satz.size(); ++f) {
                const std::string grund = unzulaessigesZeichen(satz[f]);
                if (!grund.empty())
                    throw Fehler("FB-01", ort + ", Satz " + std::to_string(s + 1) + ", Feld \"" +
                                              t.felder[f] + "\": " + grund);
                schreibeText(aus, satz[f]);
                aus += kFeldende;
            }
            aus += kSatzende;
        }
    }

    const std::string pruefsumme = crcText(aus);
    const auto& z = d.zeitstempel;
    char zeit[80];
    std::snprintf(zeit, sizeof zeit, "%02d%02d%02d%04d%02d%02d", z.sekunde, z.tag, z.stunde,
                  z.jahr, z.minute, z.monat);
    aus += kFooterbegin;
    aus += pruefsumme;
    aus += zeit;
    return aus;
}

Datei lesen(std::string_view t) {
    // Dateikennung und Version zuerst, damit fremde Dateien eine klare Meldung erhalten.
    if (t.substr(0, kKennung.size()) != kKennung)
        throw Fehler("GR-01", "Die Datei beginnt nicht mit der Dateikennung (b1)");
    std::size_t pos = kKennung.size();
    if (bisSatzende(t, pos, "GR-01", "Dateikennung") != kVersion)
        throw Fehler("GR-01", "Diese Formatversion wird nicht unterstützt");

    // Dann die Prüfsumme, damit beschädigte Dateien nicht erst mitten im Inhalt auffallen.
    if (t.size() < pos + 1 + kLaengeErsteller + kLaengeFooter ||
        t[t.size() - kLaengeFooter] != kFooterbegin)
        throw Fehler("FB-08", "Die Datei ist unvollständig oder hat keinen gültigen Footer");
    const std::string_view koerper = t.substr(0, t.size() - kLaengeFooter);
    const std::string_view footer = t.substr(t.size() - kLaengeFooter);
    if (footer.substr(1, 8) != crcText(koerper))
        throw Fehler("GR-18", "Die Prüfsumme stimmt nicht, die Datei ist beschädigt");

    Datei d;
    d.zeitstempel = leseZeitstempel(footer.substr(9));

    const std::string_view header = bisSatzende(koerper, pos, "GR-03", "Header");
    if (header.size() > kMaxFreitext)
        throw Fehler("GR-02", "Der Freitext ist länger als 512 Bytes");
    d.freitext = leseText(header, "Freitext");

    if (koerper.size() - pos < kLaengeErsteller)
        throw Fehler("GR-04", "Die Kennung des Erstellers ist kürzer als 128 Bytes");
    std::string_view ersteller = koerper.substr(pos, kLaengeErsteller);
    pos += kLaengeErsteller;
    if (!gueltigesUtf8(ersteller))
        throw Fehler("GR-04", "Die Kennung des Erstellers ist kein gültiges UTF-8");
    while (!ersteller.empty() && ersteller.back() == ' ') ersteller.remove_suffix(1);
    d.ersteller = std::string(ersteller);

    if (pos == koerper.size()) throw Fehler("GR-31", "Die Datei enthält keine Struktur");
    while (pos < koerper.size()) {
        std::string ort = "Struktur " + std::to_string(d.tabellen.size() + 1);
        const auto teile = zerlege(bisSatzende(koerper, pos, "GR-08", ort));
        if (teile.size() < 4) throw Fehler("GR-09", ort + ": Strukturbeschreibung ist unvollständig");
        if (teile[0].empty()) throw Fehler("GR-07", ort + ": Tabellenname fehlt");

        Tabelle tab;
        tab.name = leseText(teile[0], ort);
        ort = "Tabelle \"" + tab.name + "\"";
        const std::size_t felder = leseAnzahl(teile[teile.size() - 2], ort + ": Anzahl der Felder");
        const std::size_t saetze = leseAnzahl(teile.back(), ort + ": Anzahl der Sätze");
        if (felder == 0) throw Fehler("GR-11", ort + ": Anzahl der Felder ist null");
        if (felder != teile.size() - 3)
            throw Fehler("GR-29", ort + ": Anzahl der Feldnamen passt nicht zur Anzahl der Felder");
        for (std::size_t i = 0; i < felder; ++i)
            tab.felder.push_back(leseText(teile[i + 1], ort + ", Feldname"));

        // Jeder Satz belegt mindestens felder + 1 Bytes. Erst danach Speicher reservieren (FB-11).
        if (saetze > (koerper.size() - pos) / (felder + 1))
            throw Fehler("GR-15", ort + ": Die Datei enthält weniger Sätze als angegeben");
        tab.saetze.reserve(saetze);
        for (std::size_t s = 0; s < saetze; ++s) {
            const std::string satzOrt = ort + ", Satz " + std::to_string(s + 1);
            const auto werte = zerlege(bisSatzende(koerper, pos, "GR-14", satzOrt));
            if (!werte.back().empty())
                throw Fehler("GR-13", satzOrt + ": Der letzte Wert endet nicht mit Feldende");
            if (werte.size() - 1 != felder)
                throw Fehler("GR-12", satzOrt + ": " + std::to_string(werte.size() - 1) +
                                          " Werte statt " + std::to_string(felder));
            Satz satz;
            satz.reserve(felder);
            for (std::size_t i = 0; i < felder; ++i) satz.push_back(leseText(werte[i], satzOrt));
            tab.saetze.push_back(std::move(satz));
        }
        d.tabellen.push_back(std::move(tab));
    }
    return d;
}

}  // namespace b1format
