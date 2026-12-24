// Kommandozeilenprogramm: Excel nach TXT umwandeln und TXT-Dateien prüfen.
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

int start(const std::vector<fs::path>& a) {
    try {
        const std::string befehl = a.empty() ? "" : a[0].u8string();
        if (befehl == "umwandeln") return umwandeln(a);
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
