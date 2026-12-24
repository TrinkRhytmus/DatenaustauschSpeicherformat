#include "b1format/schnittstelle.hpp"

#include <fstream>
#include <system_error>

namespace b1format {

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

}  // namespace b1format
