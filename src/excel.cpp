#include "b1format/excel.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <locale>
#include <map>
#include <set>
#include <sstream>

#include "kalender.hpp"
#include "miniz.h"
#include "pugixml.hpp"
#include "zeichen.hpp"

namespace b1format {
namespace {

[[noreturn]] void fehler(const std::string& text) { throw Fehler("EXCEL", text); }

// ---------------------------------------------------------------- ZIP

class Archiv {
public:
    Archiv(std::string_view daten, std::size_t grenze) : rest_(grenze) {
        std::memset(&zip_, 0, sizeof zip_);
        if (!mz_zip_reader_init_mem(&zip_, daten.data(), daten.size(), 0))
            fehler("Die Datei ist keine gültige Excel-Datei (.xlsx)");
    }
    ~Archiv() { mz_zip_reader_end(&zip_); }
    Archiv(const Archiv&) = delete;
    Archiv& operator=(const Archiv&) = delete;

    bool lies(const std::string& name, std::string& ziel) {
        const int index = mz_zip_reader_locate_file(&zip_, name.c_str(), nullptr, 0);
        if (index < 0) return false;
        mz_zip_archive_file_stat info;
        if (!mz_zip_reader_file_stat(&zip_, static_cast<mz_uint>(index), &info))
            fehler("Der Eintrag " + name + " ist beschädigt");
        if (info.m_uncomp_size > rest_) fehler("Die Excel-Datei ist entpackt zu groß");
        ziel.resize(static_cast<std::size_t>(info.m_uncomp_size));
        rest_ -= ziel.size();
        if (!ziel.empty() && !mz_zip_reader_extract_to_mem(&zip_, static_cast<mz_uint>(index),
                                                           &ziel[0], ziel.size(), 0))
            fehler("Der Eintrag " + name + " ist beschädigt");
        return true;
    }

private:
    mz_zip_archive zip_;
    std::size_t rest_;
};

// ---------------------------------------------------------------- XML

// Manche Programme schreiben Namensräume mit Präfix (<x:row>), daher ohne Präfix vergleichen.
bool heisst(const pugi::xml_node& k, const char* name) {
    const char* n = k.name();
    const char* doppelpunkt = std::strchr(n, ':');
    return std::strcmp(doppelpunkt ? doppelpunkt + 1 : n, name) == 0;
}

pugi::xml_node kind(const pugi::xml_node& eltern, const char* name) {
    for (auto k : eltern.children())
        if (heisst(k, name)) return k;
    return {};
}

std::string inhalt(const pugi::xml_node& k) {
    std::string s;
    for (auto t : k.children())
        if (t.type() == pugi::node_pcdata || t.type() == pugi::node_cdata) s += t.value();
    return s;
}

const char* relationsId(const pugi::xml_node& k) {
    for (auto a : k.attributes()) {
        const char* p = std::strchr(a.name(), ':');
        if (p && std::strcmp(p, ":id") == 0) return a.value();
    }
    return "";
}

bool wahr(const pugi::xml_attribute& a) {
    return std::strcmp(a.value(), "1") == 0 || std::strcmp(a.value(), "true") == 0;
}

struct Xml {
    std::string puffer;
    pugi::xml_document dok;

    bool lade(Archiv& archiv, const std::string& pfad) {
        if (!archiv.lies(pfad, puffer)) return false;
        const auto r = dok.load_buffer_inplace(
            puffer.empty() ? nullptr : &puffer[0], puffer.size(),
            pugi::parse_default | pugi::parse_ws_pcdata_single);
        if (!r) fehler("Der Eintrag " + pfad + " ist kein gültiges XML");
        return true;
    }
};

// Löst einen Verweis relativ zum Ordner von "quelle" auf.
std::string aufloesen(const std::string& quelle, const std::string& ziel) {
    std::string voll = !ziel.empty() && ziel[0] == '/'
                           ? ziel.substr(1)
                           : quelle.substr(0, quelle.rfind('/') + 1) + ziel;
    std::vector<std::string> teile;
    std::istringstream strom(voll);
    for (std::string t; std::getline(strom, t, '/');) {
        if (t == "..") {
            if (!teile.empty()) teile.pop_back();
        } else if (!t.empty() && t != ".") {
            teile.push_back(t);
        }
    }
    std::string pfad;
    for (const auto& t : teile) pfad += (pfad.empty() ? "" : "/") + t;
    return pfad;
}

struct Verweis {
    std::string art, ziel;
};

std::map<std::string, Verweis> verweise(Archiv& archiv, const std::string& quelle) {
    const std::size_t schnitt = quelle.rfind('/') + 1;  // npos + 1 == 0
    Xml xml;
    std::map<std::string, Verweis> m;
    if (!xml.lade(archiv, quelle.substr(0, schnitt) + "_rels/" + quelle.substr(schnitt) + ".rels"))
        return m;
    for (auto r : kind(xml.dok, "Relationships").children()) {
        const std::string art = r.attribute("Type").value();
        m[r.attribute("Id").value()] = {art.substr(art.rfind('/') + 1),
                                        aufloesen(quelle, r.attribute("Target").value())};
    }
    return m;
}

// Excel schreibt Steuerzeichen als _x000D_.
std::string entschluesselt(const std::string& s) {
    if (s.find("_x") == std::string::npos) return s;
    std::string aus;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '_' && i + 6 < s.size() && s[i + 1] == 'x' && s[i + 6] == '_') {
            char32_t wert = 0;
            bool hex = true;
            for (std::size_t k = i + 2; k < i + 6; ++k) {
                const char c = s[k];
                int z = c >= '0' && c <= '9'   ? c - '0'
                        : c >= 'A' && c <= 'F' ? c - 'A' + 10
                        : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                               : -1;
                if (z < 0) hex = false;
                wert = wert * 16 + static_cast<char32_t>(z < 0 ? 0 : z);
            }
            if (hex && !(wert >= 0xD800 && wert <= 0xDFFF)) {
                anhaengen(aus, wert);
                i += 6;
                continue;
            }
        }
        aus += s[i];
    }
    return aus;
}

// Text aus <si> oder <is>; Teiltexte mit eigener Formatierung werden verbunden.
std::string reichtext(const pugi::xml_node& k) {
    std::string s;
    for (auto t : k.children()) {
        if (heisst(t, "t")) s += inhalt(t);
        else if (heisst(t, "r")) s += inhalt(kind(t, "t"));
    }
    return entschluesselt(s);
}

// ---------------------------------------------------------------- Zahlen und Datum

struct Zahlenformat {
    bool datum = false, zeit = false, dauer = false;
    int stellen = 0;  // Format aus reinen Nullen, z. B. "00000" für Postleitzahlen
};

Zahlenformat eingebaut(int id) {
    Zahlenformat f;
    f.datum = (id >= 14 && id <= 17) || id == 22 || (id >= 27 && id <= 31) || id == 36 ||
              (id >= 50 && id <= 58);
    f.zeit = (id >= 18 && id <= 22) || (id >= 32 && id <= 35) || (id >= 45 && id <= 47);
    f.dauer = id == 46;
    return f;
}

Zahlenformat eigenes(const std::string& code) {
    Zahlenformat f;
    bool monatOderMinute = false;
    std::string rest;
    for (std::size_t i = 0; i < code.size() && code[i] != ';'; ++i) {
        const char c = code[i];
        if (c == '"') {
            i = code.find('"', i + 1);
            if (i == std::string::npos) break;
        } else if (c == '\\' || c == '_' || c == '*') {
            ++i;
        } else if (c == '[') {
            const std::size_t ende = code.find(']', i);
            if (ende == std::string::npos) break;
            const std::string k = code.substr(i + 1, ende - i - 1);
            if (!k.empty() && (k.find_first_not_of("hH") == std::string::npos ||
                               k.find_first_not_of("mM") == std::string::npos ||
                               k.find_first_not_of("sS") == std::string::npos))
                f.dauer = true;
            i = ende;
        } else {
            rest += c;
            if (c == 'y' || c == 'Y' || c == 'd' || c == 'D') f.datum = true;
            else if (c == 'h' || c == 'H' || c == 's' || c == 'S') f.zeit = true;
            else if (c == 'm' || c == 'M') monatOderMinute = true;
        }
    }
    if (rest == "General" || rest == "GENERAL") return {};
    if (monatOderMinute && !f.zeit && !f.dauer) f.datum = true;
    if (rest.size() > 1 && rest.size() <= 15 && rest == code &&
        rest.find_first_not_of('0') == std::string::npos)
        f.stellen = static_cast<int>(rest.size());
    return f;
}

bool alsZahl(const std::string& s, double& wert) {
    std::istringstream strom(s);
    strom.imbue(std::locale::classic());  // unabhängig von der Spracheinstellung
    strom >> wert;
    return !strom.fail() && (strom.eof() || strom.peek() == std::char_traits<char>::eof()) &&
           std::isfinite(wert);
}

// Zahl mit den 15 gültigen Stellen von Excel, Dezimalpunkt, ohne Exponent.
std::string zahlText(double wert) {
    if (wert == 0) return "0";
    std::ostringstream strom;
    strom.imbue(std::locale::classic());
    strom.precision(14);
    strom << std::scientific << std::fabs(wert);  // d.dddde±xx
    const std::string s = strom.str();
    const std::size_t e = s.find('e');
    const int exponent = std::stoi(s.substr(e + 1));
    std::string ziffern = s.substr(0, 1) + s.substr(2, e - 2);
    while (ziffern.size() > 1 && ziffern.back() == '0') ziffern.pop_back();

    std::string aus = wert < 0 ? "-" : "";
    const int n = static_cast<int>(ziffern.size());
    if (exponent < 0) {
        aus += "0." + std::string(static_cast<std::size_t>(-exponent - 1), '0') + ziffern;
    } else if (exponent >= n - 1) {
        aus += ziffern + std::string(static_cast<std::size_t>(exponent - n + 1), '0');
    } else {
        aus += ziffern.substr(0, static_cast<std::size_t>(exponent) + 1) + "." +
               ziffern.substr(static_cast<std::size_t>(exponent) + 1);
    }
    return aus;
}

std::string uhrzeit(long long sekunden) {
    char p[48];
    std::snprintf(p, sizeof p, "%02lld:%02d:%02d", sekunden / 3600,
                  static_cast<int>(sekunden / 60 % 60), static_cast<int>(sekunden % 60));
    return p;
}

// Wandelt eine Excel-Datumszahl in Text. Leer, wenn sie außerhalb des Kalenders liegt.
std::string datumText(double wert, const Zahlenformat& f, bool basis1904) {
    if (wert < 0 || wert >= 2958466) return {};
    const long long gesamt = std::llround(wert * 86400.0);
    if (f.dauer) return uhrzeit(gesamt);
    long long tage = gesamt / 86400;
    const long long rest = gesamt % 86400;
    if (!f.datum && tage == 0) return uhrzeit(rest);

    std::string aus;
    if (!basis1904 && tage == 60) {
        aus = "29.02.1900";  // Excel zählt diesen nicht existierenden Tag mit
    } else {
        const long long versatz = basis1904 ? 24107 : tage < 60 ? 25568 : 25569;
        const Datum d = datumAusTagen(tage - versatz);
        char p[48];
        std::snprintf(p, sizeof p, "%02d.%02d.%04d", d.tag, d.monat, d.jahr);
        aus = p;
    }
    // Eine Uhrzeit bleibt erhalten, auch wenn das Zellformat nur das Datum zeigt.
    if (f.zeit || rest != 0) aus += " " + uhrzeit(rest);
    return aus;
}

// ---------------------------------------------------------------- Arbeitsmappe

struct Mappe {
    std::vector<std::string> texte;
    std::vector<Zahlenformat> formate;  // je Zellformat (Attribut s)
    bool basis1904 = false;
};

std::vector<Zahlenformat> ladeFormate(Archiv& archiv, const std::string& pfad) {
    std::vector<Zahlenformat> formate;
    Xml xml;
    if (pfad.empty() || !xml.lade(archiv, pfad)) return formate;
    const auto wurzel = kind(xml.dok, "styleSheet");
    std::map<int, Zahlenformat> eigene;
    for (auto n : kind(wurzel, "numFmts").children())
        eigene[n.attribute("numFmtId").as_int()] = eigenes(n.attribute("formatCode").value());
    for (auto x : kind(wurzel, "cellXfs").children()) {
        if (!heisst(x, "xf")) continue;
        const int id = x.attribute("numFmtId").as_int();
        const auto e = eigene.find(id);
        formate.push_back(e != eigene.end() ? e->second : eingebaut(id));
    }
    return formate;
}

constexpr int kMaxSpalte = 16384;
constexpr long long kMaxZeile = 1048576;

// "BC12" -> Spalte 55 (ab 1). 0 bei ungültiger Angabe.
int spalteAus(const char* bezug) {
    int spalte = 0;
    for (; *bezug >= 'A' && *bezug <= 'Z'; ++bezug) {
        spalte = spalte * 26 + (*bezug - 'A' + 1);
        if (spalte > kMaxSpalte) return 0;
    }
    return spalte;
}

std::string spaltenName(int spalte) {
    std::string s;
    for (; spalte > 0; spalte = (spalte - 1) / 26)
        s.insert(s.begin(), static_cast<char>('A' + (spalte - 1) % 26));
    return s;
}

std::string zellwert(const pugi::xml_node& c, const Mappe& mappe) {
    const std::string art = c.attribute("t").value();
    if (art == "inlineStr") return reichtext(kind(c, "is"));
    const std::string roh = inhalt(kind(c, "v"));
    if (art == "s") {
        double index = -1;
        if (roh.empty()) return {};
        if (!alsZahl(roh, index) || index < 0 || index >= static_cast<double>(mappe.texte.size()))
            fehler("Zelle " + std::string(c.attribute("r").value()) +
                   " verweist auf einen fehlenden Text");
        return mappe.texte[static_cast<std::size_t>(index)];
    }
    if (art == "str") return entschluesselt(roh);
    if (art == "b") return roh.empty() ? "" : roh == "1" || roh == "true" ? "WAHR" : "FALSCH";
    if (art == "e") return roh;
    if (art == "d") {  // ISO 8601: 2026-12-24T12:30:00
        if (roh.size() >= 10 && roh[4] == '-' && roh[7] == '-') {
            std::string aus = roh.substr(8, 2) + "." + roh.substr(5, 2) + "." + roh.substr(0, 4);
            if (roh.size() >= 19 && roh.substr(11, 8) != "00:00:00") aus += " " + roh.substr(11, 8);
            return aus;
        }
        return roh;
    }
    double wert;
    if (roh.empty() || !alsZahl(roh, wert)) return roh;
    const std::size_t stil = c.attribute("s").as_uint();
    if (stil < mappe.formate.size()) {
        const auto& f = mappe.formate[stil];
        if (f.datum || f.zeit || f.dauer) {
            const std::string d = datumText(wert, f, mappe.basis1904);
            if (!d.empty()) return d;
        } else if (f.stellen > 0 && wert >= 0 && wert == std::floor(wert) && wert < 1e15) {
            std::string s = zahlText(wert);
            if (s.size() < static_cast<std::size_t>(f.stellen))
                s.insert(0, static_cast<std::size_t>(f.stellen) - s.size(), '0');
            return s;
        }
    }
    return zahlText(wert);
}

using Zeile = std::map<int, std::string>;

// Liefert false, wenn das Blatt keine Daten enthält.
bool leseBlatt(Archiv& archiv, const std::string& pfad, const Mappe& mappe,
               const ExcelOptionen& opt, Tabelle& tab, std::vector<std::string>& warnungen) {
    Xml xml;
    if (!xml.lade(archiv, pfad)) fehler("Das Blatt \"" + tab.name + "\" fehlt in der Datei");

    std::map<long long, Zeile> zeilen;
    std::set<int> spalten;
    long long nr = 0;
    int ohneErgebnis = 0;
    for (auto r : kind(kind(xml.dok, "worksheet"), "sheetData").children()) {
        if (!heisst(r, "row")) continue;
        nr = r.attribute("r") ? r.attribute("r").as_llong() : nr + 1;
        if (nr < 1 || nr > kMaxZeile) fehler("Blatt \"" + tab.name + "\": ungültige Zeilennummer");
        int spalte = 0;
        for (auto c : r.children()) {
            if (!heisst(c, "c")) continue;
            spalte = c.attribute("r") ? spalteAus(c.attribute("r").value()) : spalte + 1;
            if (spalte < 1 || spalte > kMaxSpalte)
                fehler("Blatt \"" + tab.name + "\": ungültiger Zellbezug");
            if (kind(c, "f") && !kind(c, "v")) ++ohneErgebnis;
            std::string wert = zellwert(c, mappe);
            if (wert.empty()) continue;
            spalten.insert(spalte);
            zeilen[nr][spalte] = std::move(wert);
        }
    }
    if (ohneErgebnis > 0)
        warnungen.push_back("Blatt \"" + tab.name + "\": " + std::to_string(ohneErgebnis) +
                            " Formeln ohne gespeichertes Ergebnis wurden leer übernommen. "
                            "Die Datei einmal in Excel öffnen und speichern.");
    if (zeilen.empty()) return false;
    if (zeilen.size() > opt.maxWerte / spalten.size())
        fehler("Blatt \"" + tab.name + "\" ist zu groß");

    const Zeile& kopf = zeilen.begin()->second;
    std::set<std::string> namen;
    for (int s : spalten) {
        const auto k = kopf.find(s);
        std::string name = k != kopf.end() ? k->second : "Spalte_" + spaltenName(s);
        if (k == kopf.end())
            warnungen.push_back("Blatt \"" + tab.name + "\": Spalte " + spaltenName(s) +
                                " hat keine Überschrift und heißt jetzt \"" + name + "\".");
        if (!namen.insert(name).second)
            warnungen.push_back("Blatt \"" + tab.name + "\": Die Überschrift \"" + name +
                                "\" kommt mehrfach vor.");
        tab.felder.push_back(std::move(name));
    }
    tab.saetze.reserve(zeilen.size() - 1);
    for (auto z = std::next(zeilen.begin()); z != zeilen.end(); ++z) {
        Satz satz;
        satz.reserve(spalten.size());
        for (int s : spalten) {
            const auto w = z->second.find(s);
            satz.push_back(w != z->second.end() ? std::move(w->second) : std::string());
        }
        tab.saetze.push_back(std::move(satz));
    }
    return true;
}

}  // namespace

ExcelErgebnis leseExcel(std::string_view xlsx, const ExcelOptionen& opt) {
    if (xlsx.substr(0, 4) == std::string_view("\xD0\xCF\x11\xE0", 4))
        fehler("Die Datei ist kennwortgeschützt oder im alten Format .xls. "
               "Bitte in Excel ohne Kennwort als .xlsx speichern");
    Archiv archiv(xlsx, opt.maxEntpackt);

    std::string mappenPfad;
    for (const auto& [id, v] : verweise(archiv, ""))
        if (v.art == "officeDocument") mappenPfad = v.ziel;
    Xml xml;
    if (mappenPfad.empty() || !xml.lade(archiv, mappenPfad))
        fehler("Die Datei enthält keine Excel-Arbeitsmappe (.xlsx)");
    const auto wurzel = kind(xml.dok, "workbook");
    const auto teile = verweise(archiv, mappenPfad);

    Mappe mappe;
    mappe.basis1904 = wahr(kind(wurzel, "workbookPr").attribute("date1904"));
    for (const auto& [id, v] : teile) {
        if (v.art == "styles") mappe.formate = ladeFormate(archiv, v.ziel);
        if (v.art == "sharedStrings") {
            Xml texte;
            if (texte.lade(archiv, v.ziel))
                for (auto si : kind(texte.dok, "sst").children())
                    if (heisst(si, "si")) mappe.texte.push_back(reichtext(si));
        }
    }

    ExcelErgebnis erg;
    for (auto b : kind(wurzel, "sheets").children()) {
        if (!heisst(b, "sheet")) continue;
        Tabelle tab;
        tab.name = b.attribute("name").value();
        const auto v = teile.find(relationsId(b));
        if (v == teile.end()) fehler("Das Blatt \"" + tab.name + "\" fehlt in der Datei");
        const std::string blatt = "Blatt \"" + tab.name + "\"";
        if (v->second.art != "worksheet") {
            erg.warnungen.push_back(blatt + " enthält keine Tabelle und wurde übersprungen.");
            continue;
        }
        const std::string status = b.attribute("state").value();
        if (!opt.versteckteBlaetter && (status == "hidden" || status == "veryHidden")) {
            erg.warnungen.push_back(blatt + " ist ausgeblendet und wurde übersprungen.");
            continue;
        }
        if (leseBlatt(archiv, v->second.ziel, mappe, opt, tab, erg.warnungen))
            erg.tabellen.push_back(std::move(tab));
        else
            erg.warnungen.push_back(blatt + " ist leer und wurde übersprungen.");
    }
    if (erg.tabellen.empty()) fehler("Die Excel-Datei enthält keine Daten");
    return erg;
}

}  // namespace b1format
