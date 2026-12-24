// Import- und Export-Schnittstelle. Neue Quellen und Ziele (z. B. eine Datenbank)
// werden durch Ableiten ergänzt, ohne den Rest zu ändern.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "b1format/excel.hpp"
#include "b1format/format.hpp"

namespace b1format {

class Importquelle {
public:
    virtual ~Importquelle() = default;
    virtual Datei lesen() = 0;
    // Hinweise aus dem letzten Lesen.
    virtual std::vector<std::string> warnungen() const { return {}; }
};

class Exportziel {
public:
    virtual ~Exportziel() = default;
    virtual void schreiben(const Datei& datei) = 0;
};

// Liest vollständig aus der Quelle und schreibt erst danach in das Ziel.
void uebertragen(Importquelle& quelle, Exportziel& ziel);

// Excel als Quelle. Zeitstempel ist der Zeitpunkt des Lesens.
class ExcelQuelle : public Importquelle {
public:
    ExcelQuelle(std::string xlsx, std::string freitext, std::string ersteller,
                ExcelOptionen optionen = {});
    static ExcelQuelle ausDatei(const std::filesystem::path& pfad, std::string freitext,
                                std::string ersteller, ExcelOptionen optionen = {});
    Datei lesen() override;
    std::vector<std::string> warnungen() const override { return warnungen_; }

private:
    std::string xlsx_, freitext_, ersteller_;
    ExcelOptionen optionen_;
    std::vector<std::string> warnungen_;
};

// TXT-Datei im Datenaustausch-Speicherformat als Quelle.
class TxtQuelle : public Importquelle {
public:
    explicit TxtQuelle(std::filesystem::path pfad) : pfad_(std::move(pfad)) {}
    Datei lesen() override;

private:
    std::filesystem::path pfad_;
};

// TXT-Datei im Datenaustausch-Speicherformat als Ziel. Bei einem Fehler bleibt
// eine vorhandene Datei unverändert.
class TxtZiel : public Exportziel {
public:
    explicit TxtZiel(std::filesystem::path pfad) : pfad_(std::move(pfad)) {}
    void schreiben(const Datei& datei) override;

private:
    std::filesystem::path pfad_;
};

struct CsvOptionen {
    char trennzeichen = ';';        // so erwartet es Excel mit deutschen Einstellungen
    bool dezimalkomma = false;      // 12.5 wird 12,5
    bool ueberschreiben = false;    // vorhandene Dateien ersetzen
};

// CSV mit Kopfzeile: UTF-8 mit Byte-Order-Mark, Zeilenende CR LF, Anführungszeichen bei Bedarf.
std::string csvText(const Tabelle& tabelle, const CsvOptionen& optionen = {});

// Schreibt je Tabelle eine Datei <Vorsilbe>_<Tabelle>.csv in den Ordner.
class CsvZiel : public Exportziel {
public:
    CsvZiel(std::filesystem::path ordner, std::string vorsilbe, CsvOptionen optionen = {})
        : ordner_(std::move(ordner)), vorsilbe_(std::move(vorsilbe)), optionen_(optionen) {}
    void schreiben(const Datei& datei) override;
    // Dateien des letzten Schreibens.
    const std::vector<std::filesystem::path>& dateien() const { return dateien_; }

private:
    std::filesystem::path ordner_;
    std::string vorsilbe_;
    CsvOptionen optionen_;
    std::vector<std::filesystem::path> dateien_;
};

// Dateizugriff im Binärmodus (ANF-114).
std::string ladeDatei(const std::filesystem::path& pfad);
void speichereDatei(const std::filesystem::path& pfad, const std::string& inhalt);

}  // namespace b1format
