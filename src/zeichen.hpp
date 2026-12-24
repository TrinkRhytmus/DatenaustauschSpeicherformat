// Interne Hilfen für UTF-8 und den Zeichenvorrat.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace b1format {

// Liest das Zeichen ab pos und rückt pos weiter. Liefert false bei ungültigem UTF-8.
bool naechstesZeichen(std::string_view text, std::size_t& pos, char32_t& zeichen);

void anhaengen(std::string& ziel, char32_t zeichen);

bool gueltigesUtf8(std::string_view text);

// Zeichenvorrat nach ANF-063 bis ANF-070.
bool imZeichenvorrat(char32_t zeichen);

// Leer, wenn alles erlaubt ist, sonst eine Beschreibung des ersten unzulässigen Zeichens.
std::string unzulaessigesZeichen(std::string_view text);

}  // namespace b1format
