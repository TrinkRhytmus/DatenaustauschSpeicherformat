// Kommandozeilenprogramm: Excel nach TXT und TXT nach CSV umwandeln, TXT-Dateien prüfen.
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "b1format/schnittstelle.hpp"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace fs = std::filesystem;
using namespace b1format;

namespace {

constexpr const char* kHilfe =
    "Verwendung:\n"
    "  b1konverter umwandeln <Eingabe.xlsx> <Ausgabe.txt> [Optionen]\n"
    "  b1konverter csv <Datei.txt> [Ordner] [--dezimalkomma] [--ueberschreiben]\n"
    "      eine CSV-Datei je Tabelle; ohne Ordner neben der TXT-Datei\n"
    "  b1konverter pruefen <Datei.txt>\n"
    "\n"
    "Optionen für umwandeln:\n"
    "  --freitext <Text>      Freitext im Header (Standard: Export aus Excel)\n"
    "  --ersteller <Text>     Kennung des Erstellers (Standard: b1konverter 1.0)\n"
    "  --versteckte           ausgeblendete Tabellenblätter mit übernehmen\n"
    "  --ueberschreiben       vorhandene Ausgabedatei ersetzen\n";

void uebersicht(const Datei& d) {
    for (const auto& t : d.tabellen)
        std::cout << "  " << t.name << ": " << t.felder.size() << " Felder, " << t.saetze.size()
                  << " Sätze\n";
}

int umwandeln(const std::vector<fs::path>& a) {
    std::string freitext = "Export aus Excel", ersteller = "b1konverter 1.0";
    ExcelOptionen optionen;
    bool ueberschreiben = false;
    std::vector<fs::path> pfade;
    for (std::size_t i = 1; i < a.size(); ++i) {
        const std::string s = a[i].u8string();
        if ((s == "--freitext" || s == "--ersteller") && i + 1 < a.size())
            (s == "--freitext" ? freitext : ersteller) = a[++i].u8string();
        else if (s == "--versteckte") optionen.versteckteBlaetter = true;
        else if (s == "--ueberschreiben") ueberschreiben = true;
        else if (s.compare(0, 2, "--") == 0) { std::cerr << "Unbekannte oder unvollständige Option: " << s << "\n" << kHilfe; return 2; }
        else pfade.push_back(a[i]);
    }
    if (pfade.size() != 2) { std::cerr << kHilfe; return 2; }
    std::error_code ec;
    if (fs::equivalent(pfade[0], pfade[1], ec))
        throw Fehler("DATEI", "Eingabe und Ausgabe sind dieselbe Datei");
    if (!ueberschreiben && fs::exists(pfade[1], ec))
        throw Fehler("DATEI", "Die Ausgabedatei existiert bereits (--ueberschreiben ersetzt sie)");

    auto quelle = ExcelQuelle::ausDatei(pfade[0], freitext, ersteller, optionen);
    const Datei d = quelle.lesen();
    TxtZiel(pfade[1]).schreiben(d);
    std::cout << "Geschrieben: " << pfade[1].u8string() << "\n";
    uebersicht(d);
    for (const auto& w : quelle.warnungen()) std::cerr << "Hinweis: " << w << "\n";
    return 0;
}

int pruefen(const std::vector<fs::path>& a) {
    if (a.size() != 2) { std::cerr << kHilfe; return 2; }
    const Datei d = TxtQuelle(a[1]).lesen();
    std::cout << "Die Datei ist gültig.\n"
              << "  Freitext: " << d.freitext << "\n"
              << "  Ersteller: " << d.ersteller << "\n"
              << "  Erstellt: " << d.zeitstempel.lesbar() << "\n";
    uebersicht(d);
    return 0;
}

int csv(const std::vector<fs::path>& a) {
    CsvOptionen optionen;
    std::vector<fs::path> pfade;
    for (std::size_t i = 1; i < a.size(); ++i) {
        const std::string s = a[i].u8string();
        if (s == "--dezimalkomma") optionen.dezimalkomma = true;
        else if (s == "--ueberschreiben") optionen.ueberschreiben = true;
        else if (s.compare(0, 2, "--") == 0) { std::cerr << "Unbekannte Option: " << s << "\n" << kHilfe; return 2; }
        else pfade.push_back(a[i]);
    }
    if (pfade.empty() || pfade.size() > 2) { std::cerr << kHilfe; return 2; }
    const fs::path ordner = pfade.size() == 2 ? pfade[1] : pfade[0].parent_path();
    const Datei d = TxtQuelle(pfade[0]).lesen();
    std::error_code ec;
    if (pfade.size() == 2) fs::create_directories(ordner, ec);
    CsvZiel ziel(ordner, pfade[0].stem().u8string(), optionen);
    ziel.schreiben(d);
    for (const auto& p : ziel.dateien()) std::cout << "Geschrieben: " << p.u8string() << "\n";
    return 0;
}

int start(const std::vector<fs::path>& a) {
    try {
        const std::string befehl = a.empty() ? "" : a[0].u8string();
        if (befehl == "umwandeln") return umwandeln(a);
        if (befehl == "csv") return csv(a);
        if (befehl == "pruefen") return pruefen(a);
        std::cerr << kHilfe;
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "Fehler " << e.what() << "\n";
        return 1;
    }
}

}  // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    return start({argv + 1, argv + argc});
}
#else
int main(int argc, char** argv) { return start({argv + 1, argv + argc}); }
#endif
