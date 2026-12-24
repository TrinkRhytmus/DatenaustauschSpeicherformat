#include "zeichen.hpp"

#include <cstdio>

namespace b1format {

bool naechstesZeichen(std::string_view t, std::size_t& pos, char32_t& z) {
    if (pos >= t.size()) return false;
    const auto b = static_cast<unsigned char>(t[pos]);
    int folge;
    char32_t minimum;
    if (b < 0x80) {
        z = b;
        ++pos;
        return true;
    }
    if (b >= 0xC2 && b <= 0xDF) { z = b & 0x1F; folge = 1; minimum = 0x80; }
    else if (b >= 0xE0 && b <= 0xEF) { z = b & 0x0F; folge = 2; minimum = 0x800; }
    else if (b >= 0xF0 && b <= 0xF4) { z = b & 0x07; folge = 3; minimum = 0x10000; }
    else return false;

    if (t.size() - pos <= static_cast<std::size_t>(folge)) return false;
    for (int i = 1; i <= folge; ++i) {
        const auto c = static_cast<unsigned char>(t[pos + i]);
        if ((c & 0xC0) != 0x80) return false;
        z = (z << 6) | (c & 0x3F);
    }
    if (z < minimum || z > 0x10FFFF || (z >= 0xD800 && z <= 0xDFFF)) return false;
    pos += static_cast<std::size_t>(folge) + 1;
    return true;
}

void anhaengen(std::string& s, char32_t z) {
    if (z < 0x80) {
        s += static_cast<char>(z);
    } else if (z < 0x800) {
        s += static_cast<char>(0xC0 | (z >> 6));
        s += static_cast<char>(0x80 | (z & 0x3F));
    } else if (z < 0x10000) {
        s += static_cast<char>(0xE0 | (z >> 12));
        s += static_cast<char>(0x80 | ((z >> 6) & 0x3F));
        s += static_cast<char>(0x80 | (z & 0x3F));
    } else {
        s += static_cast<char>(0xF0 | (z >> 18));
        s += static_cast<char>(0x80 | ((z >> 12) & 0x3F));
        s += static_cast<char>(0x80 | ((z >> 6) & 0x3F));
        s += static_cast<char>(0x80 | (z & 0x3F));
    }
}

bool gueltigesUtf8(std::string_view t) {
    std::size_t pos = 0;
    char32_t z;
    while (pos < t.size())
        if (!naechstesZeichen(t, pos, z)) return false;
    return true;
}

// Die Spezifikation beschreibt den Zeichenvorrat in Worten. Diese Tabelle ist
// die einzige Stelle, an der er in Unicode-Bereiche übersetzt wird.
bool imZeichenvorrat(char32_t z) {
    struct Bereich { char32_t von, bis; };
    static constexpr Bereich bereiche[] = {
        {0x000A, 0x000A},  // Zeilenumbruch
        {0x000D, 0x000D},  // Wagenrücklauf
        {0x0020, 0x007E},  // ASCII
        {0x00A0, 0x024F},  // Latein mit Umlauten, Satz- und Sonderzeichen
        {0x0300, 0x036F},  // kombinierende Akzente (zerlegte Umlaute)
        {0x0400, 0x052F},  // Kyrillisch
        {0x0591, 0x05F4},  // Hebräisch mit Vokal- und Satzzeichen
        {0x1E00, 0x1EFF},  // Latein, darunter ẞ
        {0x2000, 0x200A},  // typografische Leerzeichen
        {0x200E, 0x200F},  // Schreibrichtung in hebräischen Texten
        {0x2010, 0x2027},  // Striche, Anführungszeichen, Auslassungspunkte
        {0x202F, 0x205E},  // weitere Satzzeichen
        {0x2070, 0x209F},  // hoch- und tiefgestellte Ziffern
        {0x20A0, 0x20CF},  // Währungen, darunter €
        {0x2100, 0x22FF},  // №, ™, Brüche, Pfeile, mathematische Zeichen
        {0xFB1D, 0xFB4F},  // hebräische Zusammensetzungen
    };
    for (const auto& b : bereiche)
        if (z >= b.von && z <= b.bis) return true;
    return false;
}

std::string unzulaessigesZeichen(std::string_view t) {
    std::size_t pos = 0;
    char32_t z = 0;
    while (pos < t.size()) {
        const std::size_t start = pos;
        if (!naechstesZeichen(t, pos, z))
            return "ungültiges UTF-8 an Byte " + std::to_string(start + 1);
        if (!imZeichenvorrat(z)) {
            char puffer[16];
            std::snprintf(puffer, sizeof puffer, "U+%04X", static_cast<unsigned>(z));
            return std::string("Zeichen ") + puffer + " an Byte " + std::to_string(start + 1) +
                   " gehört nicht zum Zeichenvorrat";
        }
    }
    return {};
}

}  // namespace b1format
