// Einlesen von Excel-Arbeitsmappen (.xlsx, .xlsm).
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "b1format/format.hpp"

namespace b1format {

struct ExcelOptionen {
    bool versteckteBlaetter = false;                    // ausgeblendete Blätter mit übernehmen
    std::size_t maxEntpackt = 512u * 1024u * 1024u;     // Schutz vor manipulierten Archiven
    std::size_t maxWerte = 20'000'000;                  // Zeilen mal Spalten je Blatt
};

struct ExcelErgebnis {
    std::vector<Tabelle> tabellen;
    std::vector<std::string> warnungen;  // z. B. übersprungene Blätter
};

// Jedes Tabellenblatt wird eine Tabelle. Die erste nicht leere Zeile liefert die Feldnamen.
ExcelErgebnis leseExcel(std::string_view xlsx, const ExcelOptionen& optionen = {});

}  // namespace b1format
