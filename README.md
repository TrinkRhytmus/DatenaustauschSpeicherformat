# Datenaustausch-Speicherformat (b1)

Umsetzung der Spezifikation in C++17: Excel-Dateien einlesen, als TXT-Datei im
Datenaustausch-Speicherformat schreiben und solche Dateien prüfen und wieder einlesen.
Das Format selbst beschreibt `Spezifikation des Datenaustausch-Speicherformats.pdf`.

## Aufbau

| Ordner | Inhalt |
|---|---|
| `include/b1format/` | Öffentliche Schnittstelle der Bibliothek |
| `src/` | Umsetzung |
| `tools/` | Kommandozeilenprogramm `b1konverter` |
| `android/` | Brücke für die Android-App (JNI und Java-Klassen) |
| `tests/` | Tests, darunter das Beispiel aus Abschnitt 12 der Spezifikation |
| `third_party/` | miniz 3.0.2 (ZIP) und pugixml 1.14 (XML), beide MIT-Lizenz |

## Bauen und testen

Benötigt werden CMake ab 3.18 und ein C++17-Compiler.

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Kommandozeile

```
b1konverter umwandeln Getraenke.xlsx Getraenke.txt --freitext "Mein Export"
b1konverter pruefen Getraenke.txt
b1konverter csv Getraenke.txt
```

`csv` schreibt je Tabelle eine Datei, z. B. `Getraenke_Liste.csv`: Semikolon als Trennzeichen,
UTF-8 mit Byte-Order-Mark. `--dezimalkomma` schreibt `12,5` statt `12.5`, damit Excel mit
deutschen Einstellungen Zahlen erkennt. Als zweites Argument ist ein Zielordner möglich.

## Verwendung in C++

```cpp
#include "b1format/schnittstelle.hpp"
using namespace b1format;

auto quelle = ExcelQuelle::ausDatei("Getraenke.xlsx", "Mein Export", "TrinkRhythmus 1.0");
TxtZiel ziel("Getraenke.txt");
uebertragen(quelle, ziel);
```

Weitere Quellen und Ziele entstehen durch Ableiten von `Importquelle` und `Exportziel`.
Fehler werden als `b1format::Fehler` gemeldet; `regel()` nennt die verletzte Regel der
Spezifikation, zum Beispiel `GR-18`.

## Verwendung in der Android-App

Diese Einbindung wurde noch nicht in einem App-Projekt gebaut; geprüft ist die Brücke mit Java auf dem PC.

1. Dieses Repository als Unterordner in das App-Projekt aufnehmen, z. B. `b1format/`.
2. In `app/build.gradle.kts` ergänzen (Pfade anpassen):

```kotlin
android {
    defaultConfig {
        externalNativeBuild { cmake { arguments += "-DANDROID_STL=c++_static" } }
    }
    externalNativeBuild { cmake { path = file("../b1format/CMakeLists.txt") } }
    sourceSets["main"].java.srcDir("../b1format/android/java")
    buildTypes { release { proguardFiles("../b1format/android/consumer-rules.pro") } }
}
```

3. In Kotlin, nicht im UI-Thread:

```kotlin
val xlsx = contentResolver.openInputStream(uri)!!.use { it.readBytes() }
val daten = B1Format.excelLesen(xlsx, "Mein Export", "TrinkRhythmus 1.0")
val txt = B1Format.txtSchreiben(daten)            // Export
val wieder = B1Format.txtLesen(txt)               // Import, vollständig geprüft
```

Eigene Daten der App exportiert `B1Format.txtSchreiben(B1Datei(freitext, ersteller, tabellen))`.

## So wird Excel übertragen

- Jedes sichtbare Tabellenblatt wird eine Tabelle. Der Blattname ist der Tabellenname.
- Die erste nicht leere Zeile liefert die Feldnamen, jede weitere nicht leere Zeile einen Satz.
- Spalten mit Werten, aber ohne Überschrift, heißen `Spalte_J` usw.
- Zahlen werden mit den bis zu 15 Stellen von Excel, mit Dezimalpunkt und ohne Währungs- oder Prozentzeichen übernommen
  (50 % wird `0.5`). Führende Nullen aus Formaten wie `00000` bleiben erhalten.
- Datum: `24.12.2026`, Uhrzeit: `07:05:00`, beides: `24.12.2026 12:30:15`, Dauer: `26:30:00`.
- Wahrheitswerte: `WAHR` und `FALSCH`. Formeln: das zuletzt gespeicherte Ergebnis.
- Ausgeblendete und leere Blätter sowie Diagrammblätter werden mit einem Hinweis übersprungen.
- Enthält eine Zelle ein Zeichen außerhalb des Zeichenvorrats (z. B. Emoji oder Tabulator),
  bricht der Export nach FB-01 mit Angabe von Tabelle, Satz und Feld ab.
- Nicht unterstützt: das alte Format `.xls` und kennwortgeschützte Dateien.

Die genauen Unicode-Bereiche des Zeichenvorrats legt die Spezifikation nicht fest. Sie stehen
an einer Stelle: `imZeichenvorrat` in `src/zeichen.cpp`.
