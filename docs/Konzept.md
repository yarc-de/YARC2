# YARC 2.0 – Hardware-Konzept (Stand 12.11.2026)

Status: **Konzept freigegeben, Schaltplan v0.1 erstellt** (`hardware/kicad/`, PDF und Stückliste in `hardware/docs/`). Es folgen Layout und Gehäuse.

## 1. Festgelegte Entscheidungen

| Thema | Entscheidung |
|---|---|
| Variante | **V2**: ESP auf der Hauptplatine, GPS extern (eigene Mini-Platine oder fertiges Modul) |
| Bezugsquellen | Reichelt und DigiKey (Module teils BerryBase/Welectron) |
| Fertigung | Prototyp **von Hand gelötet** → Kleinserie später bei JLCPCB o. ä. |
| Bauform-Regel | Nur mit dem Lötkolben lötbare Gehäuse: SOT-23, SOT-223, MSOP, SOIC, 0805-Passive. **Kein QFN/DFN, kein BGA** |
| Akku | 1× 18650 Li-Ion |
| Schloss | Servo (MG90S) mit Schaltwandler 5 V, nur zum Stellen eingeschaltet |
| Gehäuse | 150 × 100 × 70 mm (B/T/H), Klappdeckel, alle Komponenten im Deckel, nicht wasserdicht |
| Notöffnung | Ja, über verdeckten Scharnierstift (siehe Abschnitt 7). **Mit dem Schieberiegel (7b) funktioniert das nicht** (07.12.2026) |
| Ein- und Ausgaben | Taster mit LED-Ring, Piezo, OLED. **Kein** Reed-Kontakt |
| Lade-LEDs | 2 LEDs (lädt / voll) direkt neben der USB-C-Buchse |
| Firmware | ESP32-S3, Arduino/PlatformIO (wird separat entwickelt) |
| CAD | KiCad 10 (Platine), SolidCraft (Gehäuse, seit 02.12.2026; vorher Fusion 360, Sicherung in `fusion/sicherung_2026-12-02/`), Austausch per STEP |

### Änderung gegenüber dem ersten Vorschlag
Wegen der Handlöt-Regel ersetze ich zwei QFN-Bausteine:
- **Laderegler:** MCP73833 (MSOP-10) mit diskreter Lastaufteilung (Microchip AN1149) statt BQ24074 (QFN).
- **3,3-V-Regler:** LDO AP7361C (SOT-223) statt Buck-Boost TPS63802 (VSON).
  Kosten: Unter etwa 3,45 V Akkuspannung kann der LDO die 3,3 V nicht mehr halten. Das betrifft die letzten ~10 % der Kapazität. Die Firmware schaltet bei 3,4 V ohnehin ab.

## 2. Blockschaltbild

```
USB-C (16-pol, CC 2×5,1k, ESD) ── VBUS ─┬─► MCP73833 Lader (500 mA, NTC) ──► 18650 ── Schutz (AP9101C + Dual-FET) ── PTC
   │ D+/D-  ──────────────────────┐     │        STAT1 → LED rot  „lädt“              │
   │                              │     │        STAT2 → LED grün „voll“              │
   │                              │     └─► Schottky ─┐                               │
   │                              │                   ├── SYS ◄── P-FET (Lastaufteilung) ◄── VBAT
   │                              │                   │
   │                              │        Selbsthalte-Schaltung (P-FET-Lastschalter)
   │                              │          ▲ Taster (Ein)    ▲ POWER_HOLD (ESP)
   │                              │          │                 │
   │                              │        SYS_SW ─┬─► AP7361C 3,3 V ─┬─► ESP32-S3-WROOM-1
   │                              └──────────────── USB nativ ────────┤   OLED SH1106 (I²C)
   │                                               │                  └─► GPS (UART + V_BCKP)
   │                                               └─► LMR62421 5 V (EN vom ESP) ─► Servo
   │                                                   Piezo (FET), Taster-LED (FET), VBAT-ADC
```

## 3. Stromaufnahme

| Zustand | Strom (Schätzung) | Bemerkung |
|---|---|---|
| Aus | **~10–30 µA** | Schutz-IC (~3 µA), MCP1700 (1,6 µA) + GPS-Pufferung (~5–15 µA), Laderegler-Rückstrom (~1 µA), Sperrstrom D3 (temperaturabhängig). Selbsthaltezweig < 1 µA. Bei 3000 mAh unkritisch (Selbstentladung der Zelle ist größer) |
| Ein, ohne WLAN | 80–120 mA | ESP ~50 mA, GPS ~25 mA, OLED ~15 mA |
| Servo stellt | +300–700 mA für ~0,5 s | Pufferkondensator 470 µF am 5-V-Ausgang |
| Laufzeit mit 3000 mAh | ~25 h Betrieb | Entspricht tausenden Öffnungsversuchen |

Die Ruheströme sind gegenüber der Selbstentladung der Zelle (~2 %/Monat ≈ 80 µA) vernachlässigbar.

## 4. Stückliste (Vorauswahl)

Preise brutto, Stand 12.11.2026. Bei den DigiKey-Teilen sind die Bestellnummern der Hersteller angegeben.

| Pos | Funktion | Teil | Gehäuse | Quelle | ca. € |
|---|---|---|---|---|---|
| 1 | Mikrocontroller | ESP32-S3-WROOM-1-**N16R8** | Modul | Reichelt `ESP32S3WRM1N16R8` | 5,10 |
| 2 | Laderegler | Microchip MCP73833-FCI/UN | MSOP-10 | DigiKey | 1,00 |
| 3 | 3,3-V-LDO, 1 A | Diodes AP7361C-33E-13 | SOT-223 | DigiKey | 0,60 |
| 4 | 5-V-Boost Servo | TI LMR62421XMFE/NOPB | SOT-23-5 | DigiKey | 1,90 |
| 5 | Akkuschutz | Diodes AP9101CK6 + 2× AO3400A (Common Drain) | SOT-23-6 / SOT-23 | DigiKey | 1,00 |
| 6 | Lastaufteilung / Selbsthaltung / Servo-Schalter | 3× P-FET AO3401A (Alpha & Omega), 4× 2N7002, BAT54C, SS14 | SOT-23 / SMA | DigiKey | 1,50 |
| 6a | GPS-Pufferspannung 3,0 V | Microchip MCP1700T-3002E/TT (Iq 1,6 µA) | SOT-23 | DigiKey | 0,40 |
| 7 | USB-C-Buchse, USB 2.0 | Amphenol 12401948E412A, Mid-Mount in Platinenaussparung, ragt ~4,5 mm über die Kante | SMD + THT-Laschen | DigiKey | 1,10 |
| 7a | Lade-LEDs | 3 mm rot/grün liegend (Kingbright WP7104SRD/SGD), ragen ~3 mm über die Kante → Ø 3,2-mm-Bohrungen im Gehäuse | THT | DigiKey/Reichelt | 0,40 |
| 7b | USB-Halt-Jumper JP3 | Stiftleiste 1×2, RM 2,54 + Kurzschlussbrücke | THT | Reichelt | 0,20 |
| 8 | ESD-Schutz USB | TI TPD2E2U06 | SOT-553 / SC-70 | DigiKey | 0,50 |
| 9 | 18650-Halter | MPD BH-18650-PC (KiCad-Footprint vorhanden) | THT | Reichelt `HALTER MPD6` | 5,50 |
| 9a | RESET/BOOT-Taster | C&K PTS810 SJM 250 SMTR LFS | SMD 4,2 × 3,2 | DigiKey | 2 × 0,30 |
| 10 | Display | 1,3" OLED SH1106 I²C, weiß | Modul | Reichelt `DEBO OLED2 1.3` | 10,50 |
| 11 | GPS (Empfehlung) | Quectel L86-M33, Patch-Antenne integriert | LCC 18,4 mm, handlötbar | Reichelt `QTL L86-M33` | 14,75 |
| 12 | Taster | Taster mit LED-Ring, Schließer | Einbau Ø 12 mm | [Amazon B09Q8F5JR3](https://www.amazon.de/dp/B09Q8F5JR3) | – |
| 13 | Servo | MG90S, Metallgetriebe | – | Welectron (Waveshare 15024) / BerryBase | 3,50 |
| 14 | Piezo | Murata PKMCS0909E4000-R1 (SMD 9 × 9 mm) | SMD | DigiKey | 1,50 |
| 15 | Steckverbinder | JST-PH 2,0 mm (Servo 3-pol., GPS 6-pol., Taster 4-pol.), Stiftleiste OLED 4-pol. | THT | Reichelt / DigiKey | 3,00 |
| 16 | PTC-Sicherung | 1812, 2 A Haltestrom | SMD | DigiKey | 0,40 |
| 17 | Diskrete Bauteile | 29 R, 15 C, Drossel, 6 Dioden/LEDs, 9 MOSFETs, NTC – vollständig in `hardware/docs/YARC2.0_BOM.csv` | 0805 / SOT-23 / SMA | DigiKey | ~8 |
| 18 | Akku | 18650 Li-Ion, ungeschützt, ≥ 3000 mAh (z. B. Samsung 35E) | – | Reichelt | ~6 |

**Summe Bauteile ≈ 75 €** pro Gerät, ohne Platinen, Filament und Schrauben.

Noch zu klären, bevor wir bestellen:
- **Taster (Amazon B09Q8F5JR3):** LED-Spannung der gekauften Ausführung prüfen. Bei 12-V-LED trotzdem verwendbar, dann nur gedimmt oder ohne Beleuchtung.
- **OLED `DEBO OLED2 1.3`:** Pinreihenfolge (VCC/GND vertauscht bei manchen Modulen). Auf der Platine kommen Lötbrücken hin, damit beide Varianten passen.
- **AP9101C:** Genaue Bestellvariante (Spannungsschwellen) wird beim Schaltplan festgelegt.

## 4b. Bestückung bei JLCPCB (gültig ab 12.11.2026)

Die Platine wird bei JLCPCB bestückt („Economic PCBA“, nur Oberseite). Maßgeblich sind die Dateien in `hardware/rev1/fertigung/jlc/`: Gerber-ZIP, `YARC2.0_BOM_JLC.csv` und `YARC2.0_CPL_JLC.csv`, erzeugt mit `tools/jlc_export.py`. Die Tabelle oben zeigt die ursprüngliche Planung für Handlötung. Gegenüber dieser Planung wurden folgende Teile auf das JLC-Sortiment umgestellt:

| Funktion | vorher | jetzt (LCSC) | Sortiment |
|---|---|---|---|
| Laderegler | MCP73833 | TP4056 ESOP-8 (C16581), PROG 2,4 kΩ = 500 mA, TEMP-Teiler 6,8 kΩ/NTC → Laden ca. 0–42 °C | Preferred |
| Akkuschutz | AP9101CK6 | DW01A (C351410), pinkompatibel; R6 100 Ω, R7 1 kΩ | Extended |
| GPS-Puffer | MCP1700-3,0 V | XC6206P332MR (C5446), 3,3 V, Iq 1 µA | Basic |
| USB-ESD | TPD2E2U06 | USBLC6-2SC6 (C7519) | Extended |
| TVS VBUS | SMF5.0A | SMAJ5.0A (C2925443) | Preferred |
| Boost-Diode | SS24 | SS34 (C8678) | Basic |
| Spule | Bourns SRN6045TA | Sunlord SWPA6045S4R7MT (C78804), Isat 5,5 A | Extended |
| Puffer-Elkos | 2 × 220 µF | 3 × 100 µF Keramik 1206 (C15008), C15 + C23 am 5-V-Ausgang | Basic |
| RESET/BOOT | PTS810 | TS-1187A (C318884) | Basic |
| Feed-forward C22 | 680 pF | 1 nF (C46653) | Basic |
| USB-C | Amphenol Mid-Mount | HRO TYPE-C-31-M-12 (C165948), ragt nur ~1,5 mm über die Kante | Extended |

Extended mit 3 $ Aufpreis je Typ (10 Stück): ESP32-S3-WROOM-1-N16R8, AP7361C, LMR62421, USB-C, USBLC6, DW01A, Spule, Polyfuse, NTC, Piezo.
**Selbst einlöten (THT, nicht in der JLC-Stückliste):** Akkuhalter BT1, 3-mm-LEDs D1/D2, JST-Buchsen J3/J5, Stiftleisten J2/J4/JP3.
**Vor der Bestellung in der JLC-Vorschau die Lage prüfen:** ESP32 (U5), USB-C (J1), Piezo (BZ1), D6, L1, SW1/SW2. Die Drehkorrekturen für SOT-23, SOT-223, SOIC und SMA sind bereits eingerechnet.
**Gehäuse:** Für die neue USB-C-Buchse (1,5 statt 4,5 mm Überstand, Front 2 mm hinter der Außenwand) hat die rechte Deckelwand jetzt einen Durchbruch 11,3 × 6,5 mm (R2,25) für den Steckerkörper, Mitte Y 74,5 / Z 58,3 (gemessen 02.12.2026: 11,7 mm unter der Deckeloberkante; Parameter `usb_oeff_b/h`).

## 5. Pinbelegung ESP32-S3-WROOM-1-N16R8

GPIO 35–37 sind durch das Octal-PSRAM belegt. Die Strapping-Pins 0, 3, 45 und 46 bleiben frei bzw. haben nur ihre Strapping-Funktion.

| GPIO | Funktion | Richtung | Bemerkung |
|---|---|---|---|
| 0 | BOOT-Taster | In | Strapping, nur Service |
| EN | RESET-Taster | In | RC 10k/1µF |
| 1 | VSYS_ADC (Akkuspannung) | ADC1 | Teiler 1M/1M an SYS_SW: nur im eingeschalteten Zustand aktiv, 0 µA im Aus. Am USB zeigt er ~4,7 V |
| 2 | VBUS_ADC (USB erkannt) | ADC1 | Teiler 100k/47k |
| 8 | I²C SDA (OLED) | I/O | 4,7k Pull-up |
| 9 | I²C SCL (OLED) | Out | 4,7k Pull-up |
| 10 | GPS PPS | In | optional |
| 12 | Servo-PWM | Out | 50 Hz |
| 13 | 5-V-Boost Enable | Out | Pull-down, aus im Reset |
| 14 | Piezo | Out (PWM) | über N-FET |
| 15 | POWER_HOLD | Out | Selbsthaltung, Pull-down |
| 16 | Taster-Erkennung | In | über Diode, Pull-up |
| 17 | GPS RX (ESP TX) | Out | UART1 |
| 18 | GPS TX (ESP RX) | In | UART1 |
| 19 / 20 | USB D− / D+ | – | Nativer USB-Port, Flashen und serielle Konsole |
| 21 | Taster-LED | Out | über N-FET |
| 43 / 44 | UART0 TX/RX | – | Testpunkte |

## 6. Ein-/Aus-Logik

1. **Einschalten:** Tastendruck zieht das Gate des Lastschalters über eine Diode nach GND → SYS_SW, 3,3 V und ESP starten. Die Firmware setzt innerhalb von ~100 ms `POWER_HOLD` und hält sich so selbst.
2. **Ausschalten:** Die Firmware erkennt einen erneuten Druck (lang, z. B. 2 s) über GPIO 16, bringt das Schloss in den Sollzustand, speichert und nimmt `POWER_HOLD` weg.
3. **Selbstabschaltung:** Bei Zeitüberschreitung oder VBAT < 3,4 V nimmt die Firmware `POWER_HOLD` selbst weg.
4. **Am USB:** Die Lastaufteilung versorgt SYS aus VBUS. Das Gerät funktioniert also auch mit leerem Akku. Laden läuft unabhängig davon, ob das Gerät ein- oder ausgeschaltet ist.
5. **Entprellung:** RC-Glied (10k/100nF) in der Erkennungsleitung plus Software-Entprellung.

## 7. Gehäuse-Grobkonzept

- **Maße außen:** 150 × 100 mm. Deckel ~32 mm hoch, Unterteil ~38 mm. Wandstärke 2,5 mm. Material PLA oder PETG (empfohlen, wärmefester).
- **Im Deckel** (von oben nach unten):
  - Displayfenster mit Rahmen, Ø16,2-mm-Bohrung für den Taster
  - GPS-Platine direkt unter der Deckeloberseite, Patch-Antenne nach oben
  - Hauptplatine (~90 × 60 mm) auf Einschmelzmuttern M3 (Ruthex)
  - USB-C und Lade-LEDs an der Platinenkante, Ausschnitt in der Deckelwand
- **Verriegelung:** Das Servo sitzt im Deckel. Ein Riegel wird über eine Kurbel geschoben und greift in eine Lasche im Unterteil. Die Last geht dabei quer in die Führung des Riegels, nicht ins Servogetriebe.
- **Scharnier:** Gedruckte Scharnierösen mit **Stahlstift Ø 3 mm** (Silberstahl oder Edelstahl-Rundstab, ~140 mm). Der Stift ist von außen nicht zugänglich: Ein gekauftes Aufschraubscharnier wäre von außen abschraubbar und würde das Schloss aushebeln.
- **Notöffnung:** Der Scharnierstift lässt sich nur durch eine verdeckte Bohrung auf der Unterseite (z. B. unter einem Gummifuß) herausdrücken. Dann lässt sich der Deckel an der Scharnierseite abheben.

### 7a. Gehäuse v0.1 (Fusion 360, Stand 12.11.2026)

> **Hinweis:** Die Druckdateien für Rev 1 liegen in [`enclosure/rev1/`](../enclosure/rev1). Die CAD-Quellen (Fusion, SolidCraft) sind nicht Teil des öffentlichen Repos; Pfadangaben dazu in diesem Abschnitt beziehen sich auf die Entwicklungsablage.

Dateien in `fusion/` (STL Stand 01.12.2026): `YARC2.0_Unterteil.stl`, `YARC2.0_Deckel.stl`, `YARC2.0_Riegelstange.stl`, `YARC2.0_Joch.stl`, `YARC2.0_Kurbel.stl`, `YARC2.0_Stiftkappe.stl`, Testausschnitte `YARC2.0_Test_Deckel_Riegelbereich.stl` (X 36–100, Y 0–30) und `YARC2.0_Test_Unterteil_Zunge.stl` (X 38–66, Y 0–24), dazu `YARC2.0_Gehaeuse_komplett.step` (noch Stand 12.11.). Alle STL in Einbaulage.

| Bereich | Umsetzung |
|---|---|
| Außenmaße | 150 × 100 × 70 mm, Wand/Boden/Deckel 2,5 mm, Ecken R6. Teilung bei Z 38 (Unterteil 38 / Deckel 32). Zentrierrand 3 mm am Unterteil, 0,3 mm Spiel |
| Platine | Mit der Bauteilseite nach innen unter der Deckelplatte, 4 Dome Ø 7 × 4 mm mit Bohrungen Ø 4,0 × 6 mm für Ruthex M3. Der Akku bleibt beim Öffnen zugänglich, unterste Bauteilkante Z 40,6 (2,6 mm über der Trennebene) |
| Rechte Wand | USB-C-Durchbruch 11,3 × 6,5 mm, Mitte Z 58,3 (02.12.2026), für den Steckerkörper; LED-Bohrungen Mitte Z 57 (13 mm unter Oberkante) (HRO-Buchse, Front 2 mm hinter der Außenfläche), 2 × Ø 3,5 mm für die LEDs |
| Abdeckplatte | Eigenes Teil (02.12.2026), 1,5 mm (Parameter `abdeck_t`), Z 38,6–40,1, X/Y 4,7–145,3 × 4,7–95,3 (0,4 frei zum Zentrierrand). Vorne Aussparung X 38–99, Y bis 28 für Riegel, Führungen, Joch und Servo. Deckt Platine, Akku, Display, Taster und GPS ab; der Akkuhalter liegt 0,5 mm darüber. 6 × M2-Blechschraube (Ø 2,4 in der Platte) in Wandlaschen mit 45°-Schräge (druckbar ohne Stütze, Bohrung Ø 1,6 × 4,5) bei (8; 9), (8; 91), (142; 9), (142; 91), (104; 8), (75; 92). Servokabel läuft oberhalb der Platte |
| Deckel links | Displayfenster 33 × 19 mm (= schwarze Fläche, gemessen 30.11.2026), Y 69,2–88,2: 1 mm Richtung Scharnier gegenüber dem Erstentwurf (Testdruck 03.12.2026: bei Y 67,2 war unten der Glasrand zu sehen), die Fassung blieb, außen 1 mm Fase gegen Schatten. Das Modul (35,4 × 33,4, Glas 23,2 hoch) liegt mit dem Glas an der Deckelinnenseite, der Glasstreifen am Flexkabel bleibt verdeckt. Stiftleiste zum Scharnier (+Y), schwarze Fläche beginnt 6,5 mm nach der Stiftleisten-Kante. 4 Eckwinkel, innen 35,8 × 33,8 (Fixierung: Klebepad/Heißkleber). Taster Ø 12 mm. GPS: 4 Dome Ø 5, 7 mm hoch, Lochabstand 25 (X) × 18 (Y) mm um (24,5; 17), Ø 1,8 für M2-Blechschrauben. Modul 31 × 24 mm (lange Seite entlang X, belegt X 9–40, Y 5–29), Ecklöcher Ø 3, Lochmitte ca. 3 mm vom Rand (Stand 01.12.2026) |
| Scharnier | 5 Ösen Ø 8 mm (3 am Unterteil, 2 am Deckel), Stahlstift Ø 3 × 120 mm in Bohrung Ø 3,2. Links Senkung Ø 5 für die Presskappe, rechts blind mit Ø 1,5-mm-Notloch |
| Notöffnung | ~~Büroklammer ins Notloch rechts → Stift nach links herausdrücken (Kappe springt ab) → Deckel an der Scharnierseite abheben~~ **Funktioniert mit dem Schieberiegel (7b) nicht** (07.12.2026) |
| Riegel | Seit 30.11.2026 Schieberiegel mit Kurbelschleife, siehe 7b |
| Prüfung | Fusion-Kollisionsanalyse ohne Durchdringungen zwischen Gehäuse, Riegel und Platine |

**Vor dem Druck nachmessen und Parameter anpassen:** Taster-Gewindelänge (Deckelstärke 2,5 mm), GPS-Modul-Lochabstand (angenommen 25 × 18).
**Vorgemerkt (30.11.2026, nach Testdruck entscheiden):** Einschmelzmuttern Ruthex M3 × 5,7 brauchen ca. 6,7 mm Bohrtiefe, Dom (4 mm) + Deckelplatte (2,5 mm) sind nur 6,5 mm; bei `insert_t` = 6,0 bleiben 0,5 mm zur Oberseite, Domwand nur 1,5 mm. Varianten: (1) kurze M3-Einsätze ca. 4 mm, `insert_t` = 5; (2) Dome 0,7 mm höher und Ø 8, Platine 0,7 mm tiefer (Abstand tiefstes Bauteil zur Trennebene dann 1,9 statt 2,6 mm).
**Druckempfehlung:** PETG (PLA geht auch, Prototyp ist aus PLA; wird aber ab ca. 55 °C weich), Unterteil mit dem Boden nach unten, Deckel mit der Deckelplatte nach unten, 3–4 Wandlinien, Stütze nur unter den Scharnierösen.

### 7b. Schieberiegel (Fusion, Stand 01.12.2026)

Der alte Riegelarm saß direkt auf dem Servohorn. Kräfte beim Aufhebeln oder Verdrehen des Deckels gingen damit ins Servogetriebe. Er ist im Modell unterdrückt, ebenso Rahmensteg und alte Zunge. Neu: Der Servo schiebt einen Riegel, der in einer Führung im Deckel läuft und durch eine Zunge des Unterteils greift.

![Schieberiegel](YARC2.0_Riegel_iso.png)

| Teil | Umsetzung |
|---|---|
| Servo | Vorhanden ist ein **SG90** (Kunststoffgetriebe), gemessen: Gehäuse 22,6 × 11,8, Laschenauflage 16 über dem Gehäuseboden, Laschenlöcher 28 mm, Wellenende 30, Außenseite Horn 32,3. Servorahmen auf `servo_lasche` = 16 umgestellt. Die Außenseite des Horns liegt bei Z 35,2, also unter der Trennebene; der ganze Mechanismus sitzt deshalb zwischen Z 25,6 und 35,2 und ragt ins Unterteil |
| Kurbel (gedruckt) | Seit 04.12.2026 wieder Entwurf 1 auf dem Originalhorn (der Test direkt auf der Zahnwelle liegt als `solidcraft/alt/kurbel_v2_welle.json` bei): Scheibe Ø 18 × 2,5 (Z 32,7–35,2) unter dem Horn, Mittelloch Ø 6 für die Hornnabe, 2 Löcher Ø 1,6 im Abstand ±7 mm (`horn_loch_abst`) für die Hornschrauben. Die langen Hornarme werden auf 17,5 mm gekürzt, das Horn wird mit 2 kleinen Blechschrauben von oben auf die Scheibe geschraubt und mit der Originalschraube auf der Welle gehalten. Zapfen Ø 4 bei `zapfen_r` = 6 mm, 4,2 mm nach unten |
| Riegel (gedruckt) | Zweiteilig (01.12.2026), damit er sich ohne Spannung ein- und ausbauen lässt. **Riegelstange** 8,3 × 4,1 (Z 28,25–32,35, 0,15 Spiel in Tunnel und Zunge), Hub 12 mm in X, trägt die ganze Last; am rechten Ende ein Schwalbenschwanz. Die Spitze ist seit 04.12.2026 zum Einfädeln trapezförmig: auf den letzten 2 mm je Seite um 0,6 mm eingezogen (Stirn 7,1 breit), Stirn und Schrägen oben und unten mit 0,4 mm Fase. **Joch** mit Querschlitz 4,1 × 16,4 für den Zapfen, wird von unten auf den Schwalbenschwanz gesetzt und mit M2 von unten verschraubt (Bodenplatte unter dem Schwalbenschwanz). Zu: Spitze bei X 43,5, offen: X 55,5 (1 mm frei vor der Zunge). **Montage:** Servo mit Kurbel einbauen, Kurbel auf 90° (Zapfen hinten, Y ≈ 20), Stange von rechts durch beide Tunnel schieben, Joch von unten aufsetzen (Zapfen taucht in den Schlitz), M2 eindrehen |
| Führung (Deckel) | Zwei Säulen links und rechts der Zunge (X 41–49,5 und 55–61, Y 5,2–18,8) von der Deckelplatte bis Z 25,6, darin ein Tunnel 8,6 × 4,4. Die rechte Säule endet unterhalb Z 35 bei X 61, 2 mm vor dem Joch in der Endlage zu; darüber ist sie an den Servorahmen angebunden, mit Freiraum für die Servolasche. **Jochführung:** Wand hinter dem Joch (Y 24–26, X 62,5–88, Z 26,75–51,6, 0,2 Spiel), oben an den Servorahmen angebunden; sie hält das Joch gegen Kippen. **Servokabel:** offener Schlitz 3,5 mm breit in der Stirnwand auf der Wellenseite, über die volle Rahmenhöhe (Z 51–67,5), zur Innenseite und nach hinten offen. Das Kabel mit Stecker bleibt außen und rutscht beim Einsetzen des Servos in den Schlitz (01.12.2026) |
| Zunge (Unterteil) | Rippe an der Vorderwand, X 50–54,5, Y 2,8–19, Z 22–40, mit Loch 8,6 × 4,4 für den Riegel |
| Kräfte | Beim Aufhebeln wird der Riegel zweischnittig auf Abscheren belastet (links und rechts der Zunge). In der Endlage „zu“ steht die Kurbel im Totpunkt: Kräfte auf den Riegel können den Servo nicht zurückdrehen. Den Anschlag bilden die Endlagen des Servos (Kalibrierung per `servoMove/Save`), nicht das Getriebe |
| Prüfung | Kollisionsprüfung mit SG90-Attrappe (Gehäuse, Laschen, Getriebedom, Welle) in den Stellungen zu, 30°, 60°, 90°, 120°, 150° und offen: keine Durchdringungen. Montage geprüft: Stange lässt sich bei Kurbel auf 90° von rechts einschieben, ohne die Kurbel zu berühren |

Parameter: `kurbel_r`, `kurbel_d`, `kurbel_t`, `zapfen_d`, `riegel_b`, `riegel_t`, `riegel_z0`, `riegel_spiel`, `servo_horn_h`. Die Riegelgeometrie ist per Skript mit festen Werten gebaut; bei Änderungen die Features neu erzeugen.

**Offen:** Stückliste nennt noch MG90S (SG90 reicht, weil der Riegel die Last trägt). STEP neu in `fusion/sicherung_2026-12-02/` (Gesamt und je Körper, dazu .f3d und Zeitleiste als JSON), Gehäuse seit 02.12.2026 in SolidCraft (`solidcraft/`, geometrisch identisch zu Fusion geprüft). Bricht die gedruckte Riegelstange, Stahlstift als Kern vorsehen. Erster Testdruck (30.11.): Kabel passte nicht, zu viel Spiel, Joch kippte und stieß an die rechte Säule, Montage nur unter Spannung – alles in Stand 01.12. geändert, Test steht aus.

## 8. Strombudget Servo (Review 12.11.2026)

| Größe | Wert | Quelle / Rechnung |
|---|---|---|
| LMR62421 Schaltstromgrenze | min. 2,1 A, typ. 3 A | TI-Datenblatt |
| max. Ausgangsstrom bei 5 V, Vin = 3,3 V | ≈ 1,2 A (min.) | (2,1 A − ΔI/2) × (1 − D), D ≈ 0,39, ΔI ≈ 0,17 A |
| MG90S Blockierstrom bei 5 V | ca. 0,7–1 A | reicht knapp, Servo darf nicht dauerhaft blockieren |
| L1 SRN6045TA-4R7M | Isat 6,8 A, Irms 4,5 A | weit über dem Spitzenstrom von max. ~3 A |
| Akkustrom bei 1,2 A Servo + WLAN | ≈ 2,1 A + 0,35 A | 5 V × 1,2 A / (3,3 V × 0,85) |
| Abschaltschwelle Akkuschutz | ≈ 0,15 V / (2 × ~30 mΩ) ≈ 2,5 A | AP9101C VDOC (variantenabhängig) |
| Spannungseinbruch SYS_SW | ≈ 0,4–0,5 V bei 2 A | Zelle, PTC, 2 Schutz-FETs, Q3, Q4 (je ~30–60 mΩ) |

Daraus folgt: Servo-Blockade **und** WLAN-Sendebetrieb gleichzeitig liegen an der Grenze von Akkuschutz und ESP-Brownout. Gegenmaßnahmen:
- **Hardware:** AO3401A/AO3400A statt DMG2301L/DMN2041L, Softstart für den 5-V-Zweig (R31/C18), 220 µF Puffer an SYS_SW (C17).
- **Firmware:** siehe Abschnitt 9.
- **Mechanik:** Endlagen des Riegels so konstruieren, dass das Servo nicht gegen einen Anschlag fährt.

## 9. Anforderungen an die Firmware (aus der Hardware)

**Einschalten**
1. `PWR_HOLD` (IO15) so früh wie möglich auf HIGH setzen: im Bootloader-Hook (ESP-IDF `bootloader_hooks`) oder unter Arduino in `initVariant()`. PSRAM-Speichertest beim Start abschalten (`CONFIG_SPIRAM_MEMTEST=n`), sonst wird das Zeitfenster knapp.
2. C16 (10 µF) hält Q4 nach dem Loslassen des Tasters etwa 1,2 s. Der Taster muss mindestens ~50 ms gedrückt sein (Softstart über R30).
3. **Nur halten, wenn der Start gewollt war:** `PWR_HOLD` nur setzen, wenn der Reset-Grund `ESP_RST_POWERON` ist (oder USB anliegt). Bei `ESP_RST_BROWNOUT` usw. nicht halten. Sonst kann sich das Gerät beim langsamen Abschalten über einen Brownout-Reset wieder selbst einschalten.
4. Während eines Resets (Panic, `esp_restart()`, Download-Modus) ist IO15 hochohmig, und die Selbsthaltung fällt nach ~1,2 s ab. Mit gestecktem Jumper **JP3** hält stattdessen USB das Gerät an (siehe „Flashen“).

**Servo bewegen**
1. Vor der Bewegung WLAN aus oder im Leerlauf, keine Sendevorgänge.
2. `SERVO_EN` (IO13) HIGH, ~20 ms warten (Softstart), dann PWM an IO12.
3. Bewegung auf ≤ 0,6 s begrenzen, danach PWM stoppen und **IO12 LOW** treiben.
4. `SERVO_EN` LOW. Erst dann WLAN wieder aktivieren.
5. Brownout-Detektor des ESP aktiv lassen. Fällt VSYS_ADC während der Bewegung unter ~3,2 V, Bewegung abbrechen.

**Ausschalten**
1. Servo stoppen, IO12 LOW, `SERVO_EN` LOW.
2. Offene Schreibvorgänge (NVS/Flash) abschließen, Display löschen.
3. `PWR_HOLD` LOW und danach in den Deep Sleep gehen, ohne Wake-up-Quelle. Q4 sperrt über C16 innerhalb von ~1,2 s, R10 hält IO15 dabei LOW.

**Flashen**
- **Entwicklung: Jumper JP3 stecken.** Sobald USB steckt, hält Q10 das Gerät eingeschaltet, auch während Reset und Download-Modus. Arduino/esptool flashen dann über den nativen USB-Port des ESP32-S3 (USB-Serial/JTAG) mit automatischem Reset. Taster sind nicht nötig.
- **Firmware hängt / USB meldet sich nicht:** BOOT (SW2) gedrückt halten, RESET (SW1) kurz drücken, BOOT loslassen. Der ESP startet in den ROM-Download-Modus. Das geht nur mit gestecktem JP3 oder gedrücktem Haupttaster.
- **JP3 abgezogen (Feldbetrieb):** USB lädt nur. Zum Flashen den Haupttaster während des gesamten Vorgangs gedrückt halten, oder die Firmware per OTA (WLAN) aktualisieren.
- Nachteil von gestecktem JP3: Solange USB steckt, lässt sich das Gerät nicht ausschalten.

**Rückspeisung über das Servo-Signal:** Bei abgeschalteter 5-V-Versorgung darf IO12 nie HIGH sein. Zusätzlich begrenzt R22 (1 kΩ) einen solchen Strom auf < 3 mA, und R32 (100 kΩ) zieht das Signal während des ESP-Bootvorgangs nach LOW (kein Zucken).

## 10. Offene Punkte

- **AP9101C ist bei Diodes als NRND gekennzeichnet** (lieferbar, aber nicht für Neuentwicklungen empfohlen). Für den Prototyp ist er okay. Vor der Kleinserie muss ein Nachfolger her, und die Bestellvariante mit VDOC ≥ 0,15 V muss festgelegt werden.
- **R25** (Vorwiderstand Taster-LED) nach der LED-Spannung des Tasters (Amazon B09Q8F5JR3) festlegen. Die Helligkeit hängt von der Akkuspannung ab. Mit grüner LED (Vf ~2 V) ist das unkritisch, mit blauer oder weißer LED nicht.
- **Akkuwechsel:** Der AP9101C gibt nach dem Einlegen einer Zelle oft erst frei, wenn einmal USB angesteckt wurde.
- **Kein Verpolschutz der Zelle.** Option: P-FET im Pluspfad (+~30 mΩ). Mindestens deutliche +/−-Markierung im Bestückungsdruck und am Gehäuse.
- **Akkuspannung bei gestecktem USB** nicht messbar (VSYS_ADC zeigt dann VBUS − ~0,4 V).
- **C22 (Feed-forward am LMR62421):** 680 pF nach Faustformel Cf = 1/(2π·R20·8 kHz). Wert im TI-Datenblatt nicht bestätigt, Bauteil kann unbestückt bleiben. Ausgangsripple und Lastsprung am Oszilloskop prüfen.
- **Einschaltstrom Servo-Zweig** (C21-Miller-Rampe) mit dem Oszilloskop nachmessen.
- **L86-M33 V_BCKP-Bereich** im Hardware Design Guide prüfen. Mit den 3,0 V aus U7 passt es für L86 und u-blox in jedem Fall.

## 11. Nächste Schritte

1. ~~Freigabe dieses Konzepts~~ erledigt
2. ~~Schaltplan in KiCad 10 inkl. ERC~~ v0.1 erledigt: 0 ERC-Fehler, Netzliste gegen Vorgabe geprüft (`hardware/tools/verify_nets.py`)
3. ~~Layout~~ v0.2 erledigt: 100 × 70 mm, 2 Lagen, **alle Bauteile inkl. Akku auf der Bestückungsseite** (Unterseite plan → kurze Abstandshalter im Deckel, Akku ohne Demontage wechselbar), geroutet mit Freerouting, 138 GND-Stitching-Vias. DRC: 0 offen, 0 Parität-Fehler. Fertigungsdaten in `fertigung/` (Skripte: `tools/run_pcb.sh --route`, `tools/export_fab.sh`)
   Ursprünglich geplant: Layout der Hauptplatine (2 Lagen) und der GPS-Platine, DRC, Gerber-, Stücklisten- und Bestückungsdateien
4. ~~Gehäuse in Fusion 360~~ v0.1 erledigt (siehe 7a)
5. Bestellliste Reichelt/DigiKey
