#include "b1format/schnittstelle.hpp"

#include <algorithm>
#include <fstream>
#include <set>
#include <system_error>

namespace b1format {
namespace {

bool istDezimalzahl(const std::string& s) {
    const std::size_t start = !s.empty() && s[0] == '-' ? 1 : 0;
    const std::size_t punkt = s.find('.');
    if (punkt == std::string::npos || punkt == start || punkt + 1 == s.size()) return false;
    for (std::size_t i = start; i < s.size(); ++i)
        if (i != punkt && (s[i] < '0' || s[i] > '9')) return false;
    return true;
}

// Ersetzt Zeichen, die Windows oder Android in Dateinamen nicht erlauben.
std::string dateiname(std::string name) {
    for (char& c : name)
        if (static_cast<unsigned char>(c) < 0x20 || std::string("<>:\"/\\|?*").find(c) != std::string::npos)
            c = '_';
    if (name.size() > 100) {
        std::size_t ende = 100;
        while (ende > 0 && (static_cast<unsigned char>(name[ende]) & 0xC0) == 0x80) --ende;
        name.resize(ende);
    }
    return name;
}

}  // namespace

std::string ladeDatei(const std::filesystem::path& pfad) {
    std::error_code ec;
    if (std::filesystem::is_directory(pfad, ec))
        throw Fehler("DATEI", "Der Pfad ist ein Ordner: " + pfad.u8string());
    std::ifstream strom(pfad, std::ios::binary | std::ios::ate);
    if (!strom) throw Fehler("DATEI", "Datei kann nicht geöffnet werden: " + pfad.u8string());
    const std::streamoff groesse = strom.tellg();
    if (groesse < 0) throw Fehler("DATEI", "Datei kann nicht gelesen werden: " + pfad.u8string());
    std::string inhalt(static_cast<std::size_t>(groesse), '\0');
    strom.seekg(0);
    if (groesse > 0 && !strom.read(&inhalt[0], groesse))
        throw Fehler("DATEI", "Datei kann nicht gelesen werden: " + pfad.u8string());
    return inhalt;
}

void speichereDatei(const std::filesystem::path& pfad, const std::string& inhalt) {
    // Erst vollständig in eine Nebendatei, dann umbenennen (FB-06).
    std::filesystem::path neben = pfad;
    neben += ".teil";
    std::error_code ec;
    {
        std::ofstream strom(neben, std::ios::binary | std::ios::trunc);
        strom.write(inhalt.data(), static_cast<std::streamsize>(inhalt.size()));
        strom.close();
        if (!strom) {
            std::filesystem::remove(neben, ec);
            throw Fehler("DATEI", "Datei kann nicht geschrieben werden: " + pfad.u8string());
        }
    }
    std::filesystem::rename(neben, pfad, ec);
    if (ec) {
        std::error_code egal;
        std::filesystem::remove(neben, egal);
        throw Fehler("DATEI", "Datei kann nicht geschrieben werden: " + pfad.u8string());
    }
}

void uebertragen(Importquelle& quelle, Exportziel& ziel) {
    const Datei datei = quelle.lesen();
    ziel.schreiben(datei);
}

ExcelQuelle::ExcelQuelle(std::string xlsx, std::string freitext, std::string ersteller,
                         ExcelOptionen optionen)
    : xlsx_(std::move(xlsx)), freitext_(std::move(freitext)), ersteller_(std::move(ersteller)),
      optionen_(optionen) {}

ExcelQuelle ExcelQuelle::ausDatei(const std::filesystem::path& pfad, std::string freitext,
                                  std::string ersteller, ExcelOptionen optionen) {
    return {ladeDatei(pfad), std::move(freitext), std::move(ersteller), optionen};
}

Datei ExcelQuelle::lesen() {
    ExcelErgebnis e = leseExcel(xlsx_, optionen_);
    warnungen_ = std::move(e.warnungen);
    return {freitext_, ersteller_, std::move(e.tabellen), Zeitstempel::jetzt()};
}

Datei TxtQuelle::lesen() { return b1format::lesen(ladeDatei(pfad_)); }

void TxtZiel::schreiben(const Datei& datei) { speichereDatei(pfad_, b1format::schreiben(datei)); }

std::string csvText(const Tabelle& tabelle, const CsvOptionen& opt) {
    const std::string sonder = std::string("\"\r\n") + opt.trennzeichen;
    std::string aus = "\xEF\xBB\xBF";
    const auto zeile = [&](const Satz& werte, bool kopf) {
        for (std::size_t i = 0; i < werte.size(); ++i) {
            if (i > 0) aus += opt.trennzeichen;
            std::string w = werte[i];
            if (!kopf && opt.dezimalkomma && istDezimalzahl(w)) w[w.find('.')] = ',';
            // Randleerzeichen und eine Zeile aus nur einem leeren Wert blieben sonst nicht erhalten.
            const bool klammern = w.find_first_of(sonder) != std::string::npos ||
                                  (w.empty() ? werte.size() == 1 : w.front() == ' ' || w.back() == ' ');
            if (!klammern) {
                aus += w;
                continue;
            }
            aus += '"';
            for (char c : w) {
                if (c == '"') aus += '"';
                aus += c;
            }
            aus += '"';
        }
        aus += "\r\n";
    };
    zeile(tabelle.felder, true);
    for (const auto& s : tabelle.saetze) zeile(s, false);
    return aus;
}

void CsvZiel::schreiben(const Datei& datei) {
    std::vector<std::filesystem::path> pfade;
    std::set<std::string> vergeben;
    std::error_code ec;
    for (const auto& t : datei.tabellen) {
        const std::string basis = vorsilbe_ + "_" + dateiname(t.name);
        std::string name = basis;
        for (int nr = 2;; ++nr) {  // Windows unterscheidet nicht zwischen Groß und Klein
            std::string klein = name;
            std::transform(klein.begin(), klein.end(), klein.begin(),
                           [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
            if (vergeben.insert(klein).second) break;
            name = basis + "_" + std::to_string(nr);
        }
        pfade.push_back(ordner_ / std::filesystem::u8path(name + ".csv"));
        if (!optionen_.ueberschreiben && std::filesystem::exists(pfade.back(), ec))
            throw Fehler("DATEI", "Die Ausgabedatei existiert bereits: " + pfade.back().u8string());
    }
    for (std::size_t i = 0; i < pfade.size(); ++i)
        speichereDatei(pfade[i], csvText(datei.tabellen[i], optionen_));
    dateien_ = std::move(pfade);
}

}  // namespace b1format
