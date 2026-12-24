// Datenaustausch-Speicherformat (b1), Formatversion 1: Datenmodell, Schreiben und Lesen.
// Alle Zeichenketten sind UTF-8. Die Kürzel ANF, GR und FB verweisen auf die Spezifikation.
#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace b1format {

// Fehler mit der verletzten Regel der Spezifikation, z. B. "GR-18".
// Bei Fehlern außerhalb der Spezifikation steht dort "EXCEL" oder "DATEI".
class Fehler : public std::runtime_error {
public:
    Fehler(std::string regel, const std::string& text)
        : std::runtime_error(regel + ": " + text), regel_(std::move(regel)) {}
    const std::string& regel() const noexcept { return regel_; }

private:
    std::string regel_;
};

// Zeitpunkt der Erstellung in UTC.
struct Zeitstempel {
    int jahr = 1970, monat = 1, tag = 1, stunde = 0, minute = 0, sekunde = 0;

    static Zeitstempel jetzt();
    bool gueltig() const;
    std::string lesbar() const;  // "TT.MM.JJJJ HH:MM:SS UTC"
};

using Satz = std::vector<std::string>;

struct Tabelle {
    std::string name;
    std::vector<std::string> felder;
    std::vector<Satz> saetze;  // darf leer sein (ANF-052)
};

struct Datei {
    std::string freitext;    // Header, höchstens 512 Bytes in der Datei
    std::string ersteller;   // Kennung des Erstellers, höchstens 128 Bytes
    std::vector<Tabelle> tabellen;  // mindestens eine
    Zeitstempel zeitstempel;
};

constexpr std::size_t kMaxFreitext = 512;
constexpr std::size_t kLaengeErsteller = 128;

// Erzeugt den vollständigen Inhalt einer Datei. Wirft Fehler, wenn die Daten
// nicht darstellbar sind; es entsteht nie eine unvollständige oder ungültige Datei.
std::string schreiben(const Datei& datei);

// Prüft alle Gültigkeitsregeln und liefert erst danach die Daten (FB-10).
Datei lesen(std::string_view inhalt);

// CRC-32 nach ANF-097. crc32("123456789") == 0xCBF43926.
std::uint32_t crc32(std::string_view daten);

}  // namespace b1format
