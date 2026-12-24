"""Erzeugt tests/daten/beispiel.xlsx (benötigt openpyxl)."""
import datetime as dt
from pathlib import Path

from openpyxl import Workbook

wb = Workbook()
b = wb.active
# Der senkrechte Strich im Blattnamen prüft zugleich die Ersatzschreibweise.
b.title = "Getränke|Liste"
b.append(["Name", "Menge", "Preis", "Datum", "Uhrzeit", "Zeitpunkt", "PLZ", "Aktiv", "Dauer"])
b.append(["Wasser", 500, 0.1, dt.date(2026, 12, 24), dt.time(7, 5),
          dt.datetime(2026, 12, 24, 12, 30, 15), 1067, True, dt.timedelta(hours=26, minutes=30)])
b.append(['Tee "grün"', 250.5, -12.75, 1, dt.time(23, 59, 59),
          dt.datetime(2024, 2, 29), 80331, False, dt.timedelta(seconds=30), "frei"])
b["D3"].number_format = "dd/mm/yyyy"
b.append([])  # leere Zeile wird übergangen
b.append(["שלום Привет", 0.000001, 123456789012345])
for zelle in ("G2", "G3"):
    b[zelle].number_format = "00000"

t = wb.create_sheet("Text")
t["B3"] = "Feld"  # Tabelle beginnt nicht in A1
t["B4"] = "A|B~C^D\\E"
t["B5"] = "Zeile 1\nZeile 2"
t["B6"] = "  Rand  "

wb.create_sheet("Leer")
wb.create_sheet("Nur Kopf").append(["Eins", "Zwei"])
g = wb.create_sheet("Geheim")
g.append(["x"])
g.sheet_state = "hidden"

ziel = Path(__file__).parent / "daten" / "beispiel.xlsx"
ziel.parent.mkdir(exist_ok=True)
wb.save(ziel)
