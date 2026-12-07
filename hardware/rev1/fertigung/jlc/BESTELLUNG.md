# YARC 2.0 – Bestellung bei JLCPCB

Stand: 12.11.2026, Platine „YARC 2.0 – Reverse GeoCache, Rev 0.2“

## Dateien

| Datei | Zweck | Hochladen bei |
|---|---|---|
| `YARC2.0_gerber_JLC.zip` | Gerber (Kupfer, Lötstopp, Paste, Bestückungsdruck, Umriss) + Bohrdaten PTH/NPTH | „Add gerber file“ |
| `YARC2.0_BOM_JLC.csv` | Stückliste: 40 Positionen mit LCSC-Nummern | PCB Assembly → „BOM“ |
| `YARC2.0_CPL_JLC.csv` | Bestückungsdaten: 86 Bauteile, nur Oberseite | PCB Assembly → „CPL / Pick and Place“ |

## Einstellungen PCB

| Option | Wert |
|---|---|
| Base Material | FR-4 |
| Layers | 2 |
| Dimension | 100 × 70 mm (wird aus der Gerber-Datei erkannt) |
| PCB Qty | 5 |
| PCB Thickness | 1,6 mm |
| PCB Color | nach Wunsch (Grün ist am günstigsten und schnellsten) |
| Silkscreen | Weiß |
| Surface Finish | HASL bleifrei („LeadFree HASL“) |
| Outer Copper Weight | 1 oz |
| Via Covering | Tented |
| Remove Order Number | „Specify a location“ ist nicht vorbereitet, deshalb **„Yes“** (kostet ggf. einen kleinen Aufpreis) oder „No“ (JLC druckt dann eine Nummer an eine freie Stelle) |

## Einstellungen PCB Assembly

| Option | Wert |
|---|---|
| PCBA Type | Economic |
| Assembly Side | Top Side |
| PCBA Qty | 2 (oder mehr) |
| Tooling holes | Added by JLCPCB |
| Confirm Parts Placement | **Yes**: JLC prüft die Drehung vor der Fertigung |

## Prüfen im Bestellablauf

1. **BOM-Zuordnung:** Alle 40 Positionen sollten automatisch ihr LCSC-Teil finden. 10 davon sind „Extended“ (je ca. 3 $ Aufpreis): ESP32-S3-WROOM-1-N16R8, AP7361C, LMR62421, USB-C HRO, USBLC6, DW01A, Spule SWPA6045S, Polyfuse, NTC, Piezo.
2. **Bauteilvorschau (Placement):** Drehung und Lage besonders prüfen bei:
   - U5 ESP32-S3-WROOM-1: Die Antenne zeigt zur Oberkante, sie liegt über dem kupferfreien Bereich
   - J1 USB-C: Die Öffnung zeigt zur linken Platinenkante, nach außen
   - BZ1 Piezo, D6 1N4148W (Kathodenstrich), L1, SW1/SW2
   - Polarität aller Dioden (D3, D5, D7: Strich = Kathode) und der Bauteile mit Pin-1-Markierung (U1–U7, Q1–Q10)

   Die Drehkorrekturen für SOT-23, SOT-223, SOIC und SMA sind in der CPL-Datei bereits eingerechnet. Für ESP32 (U5, 3,62 mm) und USB-C (J1, 1,46 mm) ist außerdem der Versatz des Bezugspunkts eingerechnet: JLC nutzt die Mitte des Pad-Feldes, KiCad den Ursprung des Footprints.
   **Hinweis:** Das ESP32-Modul bestückt JLC nur in der **Standard-Bestückung**. Bei „Economic“ bleibt U5 abgewählt und wird von Hand eingelötet. Abweichungen lassen sich in der Vorschau direkt korrigieren.
3. **Nicht bestückt (bewusst), selbst einlöten:** BT1 Akkuhalter, D1/D2 3-mm-LEDs, J3/J5 JST-PH-Buchsen, J2/J4 Stiftleisten, JP3 Jumper-Stiftleiste. JP1/JP2 (Lötbrücken Display) je nach Pinfolge des OLED-Moduls schließen.

## Prüfstand der Daten

- ERC 0 Fehler, DRC 0 Fehler, 0 offene Verbindungen, 0 Abweichungen zwischen Schaltplan und Platine
- Kleinste Leiterbahn/Abstand 0,15 mm, kleinste Bohrung 0,3 mm, Via-Restring ≥ 0,15 mm, Kupfer zum Rand ≥ 0,3 mm
- Verbleibende DRC-Hinweise nur im Bestückungsdruck (überlappende/abgeschnittene Beschriftungen), ohne Einfluss auf die Fertigung

## Neu erzeugen

```
tools/run_pcb.sh --route     # Platine neu platzieren und routen (KiCad muss geschlossen sein)
tools/export_fab.sh          # Gerber, Bohrdaten, PDFs, STEP
python3 tools/jlc_export.py  # JLC-Stückliste und Bestückungsdaten
```
