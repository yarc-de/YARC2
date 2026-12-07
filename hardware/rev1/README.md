# Platine Rev 1 / Board rev 1

[Deutsch](#deutsch) · [English](#english)

## Deutsch

Stand der gefertigten und getesteten Platine Rev 1 (12.11.2026). Dieser Ordner ist eingefroren; weiterentwickelt wird Rev 2 in [`../kicad/`](../kicad).

| Ordner/Datei | Inhalt |
|---|---|
| `kicad/` | KiCad-10-Projekt `yarc-board` (Schaltplan, Layout, Symbolbibliothek) |
| `fertigung/gerber/`, `fertigung/YARC2.0_gerber.zip` | Gerber und Bohrdaten |
| `fertigung/jlc/` | Paket für JLCPCB (Gerber-ZIP, BOM, CPL) mit Bestellanleitung `BESTELLUNG.md` |
| `fertigung/YARC2.0_BOM.csv`, `YARC2.0_bestueckung.csv` | Stückliste, Bestückungsdaten |
| `fertigung/YARC2.0_top.pdf`, `_bottom.pdf`, `YARC2.0.step` | Lagenansichten, 3D-Modell |
| [`../docs/YARC2.0_Schaltplan.pdf`](../docs/YARC2.0_Schaltplan.pdf) | Schaltplan als PDF |

**Eckdaten:** 100 × 70 mm, 2 Lagen, ESP32-S3-WROOM-1-N16R8, 18650-Akku mit TP4056/DW01A, Selbsthaltung über den Haupttaster, 1,3"-OLED SH1106, Piezo, Servo über eigenen 5-V-Wandler (LMR62421), GPS extern über UART.

**Unterschied zur gefertigten Platine:** Im Bestückungsdruck der Unterseite steht „© 2026 yarc.de“. Alle anderen Lagen sind identisch mit den gefertigten Daten. Das 3D-Modell des Akkuhalters ist nicht enthalten (Herstellermodell).

### Bekannte Schwächen und Nacharbeit

- **R18 sauber verlöten**, sonst hängt das Gate von Q6 offen. Bewährt: 47 kΩ.
- **1 kΩ parallel zu C13.** Ohne ihn bleibt der Wandlereingang bei abgeschalteten 5 V auf ca. 1,9 V, U6 läuft mit angestecktem Servo in Stößen weiter, und das Display zeigt Pixelmüll.
- **22 µF (1206) zusätzlich am Ausgang des LDO** (Rev 2 hat ihn als C25 fest).
- **Servo stört Display und USB:** Der Schaltknoten des 5-V-Wandlers liegt im Layout neben I²C und Display-Versorgung. Die Firmware schaltet die 5 V nur während der Bewegung ein und startet das Display danach neu. Die USB-Verbindung kann beim Fahren abbrechen (nach Neustecken wieder da). Rev 2 hat keinen 5-V-Wandler mehr.
- **Jumper JP3** („USB-Halt“) für die Entwicklung stecken: Dann hält USB das Gerät eingeschaltet, auch beim Flashen.
- **Lötbrücken JP1/JP2** passend zur Pinfolge des OLED-Moduls setzen (VCC-GND-SCL-SDA: beide 2–3, GND-VCC-SCL-SDA: beide 1–2).

Inbetriebnahme Schritt für Schritt: [`firmware/yarc_testapp/README.md`](../../firmware/yarc_testapp/README.md). Alle Änderungen für Rev 2: [`../docs/Rev2-Aenderungen.md`](../docs/Rev2-Aenderungen.md).

## English

Board rev 1 as manufactured and tested (12 Nov 2026). This folder is frozen; development continues with rev 2 in [`../kicad/`](../kicad).

**Key data:** 100 × 70 mm, 2 layers, ESP32-S3-WROOM-1-N16R8, 18650 cell with TP4056/DW01A, soft power latch via the main button, 1.3" SH1106 OLED, piezo, servo powered by its own 5 V boost (LMR62421), external GPS via UART.

**Difference from the manufactured board:** the bottom silkscreen reads "© 2026 yarc.de". All other layers are identical to the production data. The battery holder 3D model is not included (manufacturer model).

**Known issues and rework:**
- Solder R18 properly (47 kΩ works), otherwise the gate of Q6 floats.
- Add 1 kΩ in parallel to C13, otherwise the boost keeps pulsing with the servo connected and the display shows garbage.
- Add 22 µF (1206) at the LDO output.
- The boost converter disturbs I²C and USB while the servo moves (layout). The firmware powers 5 V only during movement and re-initialises the display afterwards. Rev 2 drops the boost converter.
- Fit jumper JP3 during development so USB keeps the board powered while flashing.
- Set solder jumpers JP1/JP2 to match your OLED pin order (VCC-GND-SCL-SDA: both 2–3, GND-VCC-SCL-SDA: both 1–2).

Bring-up guide (German): [`firmware/yarc_testapp/README.md`](../../firmware/yarc_testapp/README.md).
