// Tests ohne Fremdbibliothek. Aufruf: b1tests <Ordner mit Testdaten>
#include <filesystem>
#include <functional>
#include <iostream>
#include <string>

#include "b1format/schnittstelle.hpp"

using namespace b1format;
namespace fs = std::filesystem;

static int fehlerzahl = 0, anzahl = 0;

static void gleich(const std::string& ist, const std::string& soll, const std::string& name) {
    ++anzahl;
    if (ist == soll) return;
    ++fehlerzahl;
    std::cerr << "FEHLER " << name << "\n  soll: " << soll << "\n  ist:  " << ist << "\n";
}

static void wirft(const std::string& regel, const std::string& name, const std::function<void()>& f) {
    std::string ist = "kein Fehler";
    try { f(); } catch (const Fehler& e) { ist = e.regel(); }
    gleich(ist, regel, name);
}

// Setzt Prüfsumme und Zeitstempel hinter einen (absichtlich falschen) Inhalt.
static std::string mitFooter(const std::string& koerper, const std::string& zeit = "00241220263012") {
    char p[9];
    std::snprintf(p, sizeof p, "%08lX", static_cast<unsigned long>(crc32(koerper)));
    return koerper + "^" + p + zeit;
}

static Datei beispiel() {
    Datei d;
    d.freitext = "TrinkRhythmus Export";
    d.ersteller = "TrinkRhythmus v1.0";
    d.zeitstempel = {2026, 12, 24, 12, 30, 0};
    d.tabellen = {
        {"Getraenke", {"Name", "Menge", "Einheit"},
         {{"Wasser", "500", "ml"}, {"Tee", "250", "ml"}, {"Kaffee", "150", "ml"}}},
        {"Eintraege", {"Datum", "Getraenk", "Menge"},
         {{"24.12.2026", "Wasser", "500"}, {"24.12.2026", "Tee", "250"},
          {"24.12.2026", "Kaffee", "150"}}}};
    return d;
}

static void testeFormat() {
    gleich(std::to_string(crc32("123456789")), std::to_string(0xCBF43926u), "ANF-098 CRC-32");

    // Beispiel aus Abschnitt 12 der Spezifikation, Byte für Byte.
    const std::string soll =
        "(b1)|1~TrinkRhythmus Export~TrinkRhythmus v1.0" + std::string(110, ' ') +
        "Getraenke|Name|Menge|Einheit|3|3~Wasser|500|ml|~Tee|250|ml|~Kaffee|150|ml|~"
        "Eintraege|Datum|Getraenk|Menge|3|3~24.12.2026|Wasser|500|~24.12.2026|Tee|250|~"
        "24.12.2026|Kaffee|150|~^C04F934500241220263012";
    gleich(schreiben(beispiel()), soll, "Beispiel schreiben");
    gleich(schreiben(lesen(soll)), soll, "Beispiel lesen und schreiben");
    gleich(std::to_string(soll.size()), "355", "Länge des Beispiels");

    // Trenner, Sprachen, Zeilenumbrüche, leere Werte und leere Tabellen bleiben erhalten.
    Datei d = beispiel();
    d.freitext = "a|b~c^d\\e";
    d.ersteller = "Trenner ^~| sind hier frei \xF0\x9F\x98\x80";
    d.tabellen = {{"T|1", {"F~1", ""}, {{"A|B", "\\p"}, {"", "Zeile 1\r\nZeile 2"},
                                         {"Grüße ẞ", "שָׁלוֹם Привет ё № €"}}},
                  {"Leer", {"X"}, {}}};
    const std::string s = schreiben(d);
    const Datei r = lesen(s);
    gleich(r.freitext, d.freitext, "Freitext mit Trennern");
    gleich(r.ersteller, d.ersteller, "Ersteller mit Trennern");
    gleich(r.tabellen.at(0).name, "T|1", "Tabellenname");
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t k = 0; k < 2; ++k)
            gleich(r.tabellen[0].saetze[i][k], d.tabellen[0].saetze[i][k], "Wert unverändert");
    gleich(std::to_string(r.tabellen[1].saetze.size()), "0", "leere Tabelle");
    gleich(s.find("A\\pB|") != std::string::npos ? "ja" : "nein", "ja", "ANF-119");

    // Jede einzelne Änderung vor dem Footer und jede Kürzung muss auffallen.
    int unbemerkt = 0;
    for (std::size_t i = 0; i < soll.size() - 14; ++i) {
        std::string k = soll;
        k[i] = static_cast<char>(k[i] ^ 1);
        try { lesen(k); ++unbemerkt; } catch (const Fehler&) {}
    }
    for (std::size_t i = 0; i < soll.size(); ++i)
        try { lesen(soll.substr(0, i)); ++unbemerkt; } catch (const Fehler&) {}
    gleich(std::to_string(unbemerkt), "0", "unbemerkte Beschädigungen");

    // Gültigkeitsregeln
    const std::string kopf = "(b1)|1~F~" + std::string(128, ' ');
    const auto liest = [](std::string t) { return [t] { lesen(t); }; };
    gleich(lesen(mitFooter(kopf + "T|A|1|1~x|~")).tabellen[0].saetze[0][0], "x", "kleinste Datei");
    wirft("GR-01", "fremde Datei", liest("PK\x03\x04"));
    wirft("GR-01", "andere Version", liest(mitFooter("(b1)|2~F~" + std::string(128, ' ') + "T|A|1|0~")));
    wirft("GR-02", "Freitext zu lang", liest(mitFooter("(b1)|1~" + std::string(513, 'a') + "~" + std::string(128, ' ') + "T|A|1|0~")));
    wirft("GR-04", "Ersteller kein UTF-8", liest(mitFooter("(b1)|1~F~\xFF" + std::string(127, ' ') + "T|A|1|0~")));
    wirft("GR-07", "ohne Tabellenname", liest(mitFooter(kopf + "|A|1|0~")));
    wirft("GR-09", "Strukturbeschreibung kurz", liest(mitFooter(kopf + "T|1~")));
    wirft("GR-11", "führende Null", liest(mitFooter(kopf + "T|A|1|01~x|~")));
    wirft("GR-11", "null Felder", liest(mitFooter(kopf + "T|A|0|0~")));
    wirft("GR-12", "zu viele Werte", liest(mitFooter(kopf + "T|A|1|1~x|y|~")));
    wirft("GR-13", "letzter Wert ohne Feldende", liest(mitFooter(kopf + "T|A|1|1~xy~")));
    wirft("GR-15", "zu wenige Sätze", liest(mitFooter(kopf + "T|A|1|9~x|~")));
    wirft("GR-15", "riesige Satzzahl", liest(mitFooter(kopf + "T|A|1|18446744073709551615~x|~")));
    wirft("GR-11", "Überlauf der Satzzahl", liest(mitFooter(kopf + "T|A|1|99999999999999999999999~x|~")));
    wirft("GR-18", "falsche Prüfsumme", liest(kopf + "T|A|1|1~x|~^0000000000241220263012"));
    wirft("GR-21", "Tabulator", liest(mitFooter(kopf + "T|A|1|1~a\tb|~")));
    wirft("GR-24", "Monat 13", liest(mitFooter(kopf + "T|A|1|0~", "00241220263013")));
    wirft("GR-25", "29.02. ohne Schaltjahr", liest(mitFooter(kopf + "T|A|1|0~", "00291220263002")));
    wirft("GR-26", "Stunde 24", liest(mitFooter(kopf + "T|A|1|0~", "00242420263012")));
    wirft("GR-29", "Feldzahl falsch", liest(mitFooter(kopf + "T|A|B|3|0~")));
    wirft("GR-30", "Ersatzschreibweise", liest(mitFooter(kopf + "T|A|1|1~a\\x|~")));
    wirft("ANF-061", "Trenner im Freitext", liest(mitFooter("(b1)|1~a|b~" + std::string(128, ' ') + "T|A|1|0~")));
    wirft("GR-31", "keine Struktur", liest(mitFooter(kopf)));
    wirft("FB-08", "Bytes nach dem Footer", liest(mitFooter(kopf + "T|A|1|0~") + "\n"));

    // Erzeuger
    const auto schreibt = [](const std::function<void(Datei&)>& aendern) {
        return [aendern] { Datei x = beispiel(); aendern(x); schreiben(x); };
    };
    wirft("FB-01", "Emoji im Wert", schreibt([](Datei& x) { x.tabellen[0].saetze[0][0] = "\xF0\x9F\x98\x80"; }));
    wirft("FB-02", "keine Tabelle", schreibt([](Datei& x) { x.tabellen.clear(); }));
    wirft("GR-12", "Satz zu kurz", schreibt([](Datei& x) { x.tabellen[0].saetze[0].pop_back(); }));
    wirft("ANF-016", "Freitext mit Ersatz zu lang", schreibt([](Datei& x) { x.freitext = std::string(257, '|'); }));
    wirft("ANF-022", "Ersteller zu lang", schreibt([](Datei& x) { x.ersteller = std::string(129, 'x'); }));
}

static std::string alsText(const Tabelle& t) {
    std::string s = t.name + ":";
    for (const auto& f : t.felder) s += f + ";";
    for (const auto& z : t.saetze) {
        s += "\n";
        for (const auto& w : z) s += w + ";";
    }
    return s;
}

static void testeExcel(const fs::path& daten) {
    auto quelle = ExcelQuelle::ausDatei(daten / "beispiel.xlsx", "Test", "b1tests");
    const Datei d = quelle.lesen();
    gleich(std::to_string(d.tabellen.size()), "3", "Anzahl der Tabellen");
    gleich(alsText(d.tabellen[0]),
           "Getränke|Liste:Name;Menge;Preis;Datum;Uhrzeit;Zeitpunkt;PLZ;Aktiv;Dauer;Spalte_J;\n"
           "Wasser;500;0.1;24.12.2026;07:05:00;24.12.2026 12:30:15;01067;WAHR;26:30:00;;\n"
           "Tee \"grün\";250.5;-12.75;01.01.1900;23:59:59;29.02.2024 00:00:00;80331;FALSCH;00:00:30;frei;\n"
           "שלום Привет;0.000001;123456789012345;;;;;;;;",
           "Blatt mit allen Datentypen");
    gleich(alsText(d.tabellen[1]), "Text:Feld;\nA|B~C^D\\E;\nZeile 1\nZeile 2;\n  Rand  ;", "Blatt mit Sonderzeichen");
    gleich(alsText(d.tabellen[2]), "Nur Kopf:Eins;Zwei;", "Blatt ohne Sätze");
    std::string w;
    for (const auto& x : quelle.warnungen()) w += x + "\n";
    gleich(w,
           "Blatt \"Getränke|Liste\": Spalte J hat keine Überschrift und heißt jetzt \"Spalte_J\".\n"
           "Blatt \"Leer\" ist leer und wurde übersprungen.\n"
           "Blatt \"Geheim\" ist ausgeblendet und wurde übersprungen.\n",
           "Hinweise");

    // Excel -> TXT-Datei -> wieder lesen
    const fs::path txt = fs::temp_directory_path() / fs::u8path("b1tests_Grüße.txt");
    TxtZiel ziel(txt);
    uebertragen(quelle, ziel);
    const Datei r = TxtQuelle(txt).lesen();
    for (std::size_t i = 0; i < 3; ++i)
        gleich(alsText(r.tabellen[i]), alsText(d.tabellen[i]), "Excel nach TXT und zurück");
    fs::remove(txt);

    wirft("EXCEL", "keine Excel-Datei", [] { leseExcel("kein Archiv"); });
    wirft("EXCEL", "altes xls", [] { leseExcel("\xD0\xCF\x11\xE0 alt"); });
    wirft("EXCEL", "Größengrenze", [&] {
        ExcelOptionen o;
        o.maxEntpackt = 1000;
        leseExcel(ladeDatei(daten / "beispiel.xlsx"), o);
    });
    wirft("DATEI", "fehlende Datei", [&] { ladeDatei(daten / "gibt_es_nicht"); });
}

static void testeCsv() {
    const Tabelle t{"A/B", {"Text", "Zahl;x"},
                    {{"a;b \"c\"", "-12.5"}, {"Zeile 1\nZeile 2", "24.12.2026"}, {" Rand", "1.2.3"}, {"", ""}}};
    CsvOptionen o;
    gleich(csvText(t, o),
           "\xEF\xBB\xBFText;\"Zahl;x\"\r\n\"a;b \"\"c\"\"\";-12.5\r\n\"Zeile 1\nZeile 2\";24.12.2026\r\n"
           "\" Rand\";1.2.3\r\n;\r\n", "CSV");
    o.dezimalkomma = true;
    const std::string k = csvText(t, o);
    gleich(k.find(";-12,5\r") != std::string::npos && k.find("24.12.2026") != std::string::npos &&
                   k.find("1.2.3") != std::string::npos ? "ja" : "nein", "ja", "CSV mit Dezimalkomma");

    const fs::path ordner = fs::temp_directory_path() / "b1tests_csv";
    fs::remove_all(ordner);
    fs::create_directories(ordner);
    Datei d = beispiel();
    d.tabellen = {t, {"a|b", {"x"}, {}}};
    CsvZiel ziel(ordner, "Export");
    ziel.schreiben(d);
    gleich(ziel.dateien()[0].filename().u8string() + " " + ziel.dateien()[1].filename().u8string(),
           "Export_A_B.csv Export_a_b_2.csv", "CSV-Dateinamen");
    gleich(ladeDatei(ziel.dateien()[0]), csvText(t), "CSV-Datei");
    wirft("DATEI", "CSV nicht überschreiben", [&] { ziel.schreiben(d); });
    fs::remove_all(ordner);
}

int main(int argc, char** argv) {
    try {
        testeFormat();
        testeCsv();
        testeExcel(argc > 1 ? fs::path(argv[1]) : fs::path("tests/daten"));
    } catch (const std::exception& e) {
        std::cerr << "Abbruch: " << e.what() << "\n";
        return 1;
    }
    std::cout << anzahl - fehlerzahl << " von " << anzahl << " Prüfungen bestanden\n";
    return fehlerzahl ? 1 : 0;
}
