# YARC 2.0 – Änderungen für Platine Rev 2

Sammlung aus der Inbetriebnahme von Rev 1 (Test-App `firmware/yarc_testapp`) und den Entscheidungen vom 05.12.2026.

**Stand 05.12.2026:** Der Schaltplan Rev 2 ist erzeugt (`tools/gen_yarc.py`). ERC: 0 Fehler, Netzliste gegen `tools/intended_nets.json` geprüft. Ausgabe: `YARC2.0_Schaltplan_Rev2.pdf`, `YARC2.0_BOM_Rev2.csv`. Rev 1 bleibt eingefroren in `rev1/` (KiCad und Fertigungsdaten).
**Schaltplan-Prüfung 05.12.2026:** grüne LEDs getauscht (siehe Status-LEDs), sonst ohne Fehler; Anmerkungen unter „Hinweise aus der Prüfung“.
**Layout 06.12.2026:** neu angeordnet für das aufgesteckte Display, 80 × 65 mm, 2 Lagen, vollständig geroutet. DRC: 0 Fehler, 0 offene Verbindungen. Details unter „Layout Rev 2“.
**Offen:** Gehäuse-Anpassung, Firmware, Fertigungsdaten (Gerber/CPL) für Rev 2.

Legende: [x] im Schaltplan umgesetzt, Layout-Punkte bleiben offen ([ ]). ~~Durchgestrichen~~ = entfällt.

## Entscheidungen Rev 2

| Thema | Entscheidung | Grund |
|---|---|---|
| Akku | **14500 Li-Ion** (Größe von AA, ~20 g, 800–1000 mAh) im AA-Halter Keystone 2460 | 18650 zu groß und zu schwer. Gegen 16340: Verwechslung mit der Primärzelle CR123A (3 V, lässt sich nicht von einem leeren Li-Ion unterscheiden), weniger Kapazität. Gegen LiPo: weiche Hülle, Aufblähen, Steckerpolung |
| Antrieb | **N20-Getriebemotor** (6 V, 100–150 U/min) an **DRV8837**, zwei Endschalter D2F | Kein 5-V-Boost mehr: Die Ursache der Display-Störungen fällt weg, und der Anlaufstrom am kleinen Akku sinkt deutlich. Mechanik: `solidcraft/n20/` |
| GPS | **Quectel L76K** (L76KB-A58, LCSC C2916234) auf der Platine, passive Keramik-Patch-Antenne 25 × 25 mm auf der Deckelseite | ca. 7–9 $ je Box statt über 15 € plus Modulplatine. Die Patch-Antenne nutzt die GND-Fläche der Platine |
| Display | **7-polige Buchse J4:** 1,3" SH1106 (4-polig, Pins 1–4) oder 2,42" SSD1309 (7-polig, auf I²C umgelötet) | Das 2,42" ist draußen deutlich besser lesbar. Erkennung über die I²C-Adresse (0x3C / 0x3D). RES ersetzt den geplanten P-FET in der Display-Versorgung |
| LEDs | Alle LEDs SMD 0603, von JLC bestückt, am Platinenrand | Weniger Handlötarbeit, Lade-LEDs von außen sichtbar (Loch oder Lichtleiter) |

## Akku 14500 (neu)

- [x] **BT1:** AA-Halter Keystone 2460 für eine 14500-Zelle. Aufdruck bzw. Aufkleber „nur Li-Ion 14500, 3,7 V“.
  - Zelle: **ungeschützte 14500 mit Pluspol-Nippel** (button top), ca. 50,5 mm lang. Geschützte Zellen sind 52–53 mm lang und klemmen im AA-Halter. Der Schutz sitzt ohnehin auf der Platine (DW01A).
- [x] **Verpolschutz Q11** (AO3401A, Gate über R36 an Zellen-Minus): Bei falsch eingelegter Zelle sperren Kanal und Body-Diode, richtig eingelegt leitet er beim Laden und beim Entladen.
- [x] **Ladestrom 360 mA:** R3 = 3,3 kΩ statt 2,4 kΩ, das sind 0,4 C bei einer 14500.
- [x] **Laden abschaltbar:** CE des TP4056 über R37 an VBUS, die Firmware sperrt über CHG_OFF (IO39) und Q12. Ohne Firmware ist das Laden freigegeben. Die Firmware sperrt, wenn VBAT beim Einlegen unter ca. 2,5 V liegt, also bei einer Alkaline- oder NiMH-Zelle.
  - Einschränkung: Das wirkt nur bei eingeschalteter Box. Eine Alkaline-Zelle in einer ausgeschalteten Box am USB lädt der TP4056 mit Erhaltungsstrom (ca. 36 mA). Deshalb der Aufdruck.
- [x] **Layout:** Halter auf F unter dem Display (y 8–26). [ ] Zellwechsel: Das Display muss dafür nicht ab, die Zelle ist von der Gehäuseseite (F) aus zugänglich. Mit dem Gehäuse prüfen. NTC TH1 sitzt beim Lader, nicht an der Zelle: Er misst eher die Platinentemperatur.

## Akku-Überwachung

- [x] **VBAT direkt messen:** Teiler R40/R41 (1 MΩ / 1 MΩ) an VBAT_ADC (IO4). Q13/Q14 schalten ihn nur bei eingeschaltetem Gerät zu: Im Aus fließt kein Strom, und der ESP wird nicht über den ADC-Pin rückgespeist. Damit ist der Akkustand auch am USB messbar.
- [x] **Ladezustand lesbar:** CHRG an IO7, STDBY an IO38, jeweils über 100 kΩ in Reihe. Pull-up sind die Lade-LEDs (nur mit USB gültig).

## N20-Antrieb (ersetzt den 5-V-Boost; Servo weiter möglich, siehe unten)

- [x] **U8 DRV8837** (LCSC C39159): VM an SYS_SW, VCC und nSLEEP an 3V3, IN1/IN2 an IO12/IO13 mit 100 kΩ Pull-down. Abblockung C26/C27 (VM), C28 (VCC).
- [x] **J6 (JST-XH 5-polig, Raster 2,5 mm):** 1/2 Motor, 3 Endschalter „zu“, 4 Endschalter „offen“, 5 GND.
- [x] **Endschalter:** Schließer nach GND, Pull-up 10 kΩ, 1 kΩ + 100 nF zur Entprellung und als ESD-Schutz. „zu“ an IO5, „offen“ an IO6.
- [ ] **100 nF direkt am Motor** löten (Entstörung), nicht auf der Platine.
- [x] **Layout:** Motorleitungen 0,3 mm breit (mehr passt nicht zwischen die 0,5-mm-Pads des DRV8837; reicht für den Blockierstrom < 1 A auf kurzer Strecke). U8 sitzt direkt an J6, die Ausgänge zeigen zur Buchse.
- Firmware: Ablauf mit Endschaltern, Timeout und Nachlauf von ca. 18° bis zum Totpunkt (siehe `solidcraft/n20/LIESMICH.md`).

## Servo als Alternative zum N20 (06.12.2026)

Die Platine unterstützt beide Antriebe. Wer bastelt, entscheidet selbst: N20 an J6 oder Servo an J7. Die Firmware wählt per Einstellung.

- [x] **J7:** Stiftleiste 3-polig RM 2,54 im Servo-Standard: 1 GND (braun), 2 V+ (rot), 3 Signal (orange). Der Servostecker passt direkt. Nicht von JLC bestückt, selbst einlöten.
- [x] **Versorgung direkt aus SYS_SW** (3,0–4,2 V am Akku, ca. 4,7 V am USB), kein 5-V-Boost. Q15 (AO3401A) schaltet die Servo-Versorgung, Q16 (2N7002) steuert ihn mit 3,3 V an. R57 100 kΩ hält Q15 ohne Firmware gesperrt, R58 100 kΩ hält Q16 aus. C40 22 µF puffert am Servo.
- [x] **Signal** über R59 1 kΩ (Schutz am Kabel) von IO41, **Freigabe** über IO40.
- [x] **Empfohlener Servo: Feetech FT90B** (9 g, digital, laut Hersteller 3,0–4,8 V, ca. 1 kg·cm bei 3 V). Die üblichen SG90/FS90 sind für 4,8–6 V spezifiziert und laufen an 3,7 V nur schwach oder gar nicht. Beim Kauf auf „Feetech“ und die Spannungsangabe achten, es gibt viele Nachbauten.
- [x] **Layout:** J7 an der Kante zur Mechanik unter J3, Q15/Q16/R57/R58 direkt daneben, R59/C40 unterhalb von J7.
- Firmware: Servo nur bei VBAT über ca. 3,4 V fahren, sonst warnen. Vor dem Fahren IO40 einschalten, danach Signal stoppen und IO40 wieder aus (Ruhestrom). Der Servo hat keine Endschalter: Anschlag in Grad einstellbar.
- Gehäuse: Die Servo-Mechanik braucht eigene Halterung und eigenen Riegel. Das ist eine eigene Aufgabe im Gehäuse-Thread.

**Entfallen mit dem N20** (Rev-1-Punkte zu Boost und Servo):
- ~~EN von U6 an eigenen GPIO~~, ~~Entladewiderstände an BOOST_VIN und +5V~~, ~~R18 kleiner~~
- ~~Hot Loop klein halten~~, ~~GND-Fläche unter dem Boost~~, ~~J2 nahe an den Boost~~
- ~~Elko und Stromreserve für den Servo~~, ~~Servo-Signal auf 5 V~~, ~~MG90S empfehlen~~, ~~SERVO_PWM nicht über SCL~~
- Weggefallene Bauteile: U6 LMR62421, L1, D5, Q6, Q7, R18–R22, R31, R32, C13–C15, C18, C21–C23, J2, TP9 (+5V)

## Display (J4) und I²C

- [x] **J4 als 7-polige Buchse** auf der Deckelseite der Platine. Das Display steckt direkt auf, ohne Kabel. Belegung: 1 GND/VCC, 2 VCC/GND (JP1/JP2), 3 SCL, 4 SDA, 5 RES, 6 DC = SA0, 7 CS.
  - 1,3" SH1106 (4-polig) steckt in den Pins 1–4.
  - 2,42" SSD1309: vorher auf dem Modul auf I²C umlöten, Pinfolge des gekauften Moduls prüfen.
- [x] **RES** über R54 an 3V3 und an IO11 (DISP_RES). **DC** über R55 auf High: SSD1309 unter 0x3D, SH1106 unter 0x3C. **CS** auf GND.
- [x] **Abblockung an J4:** C31 10 µF, C32 100 nF, C33 22 µF (das 2,42" zieht bei viel weißer Fläche mehr Strom).
- [x] Optional: **100 pF an SDA/SCL** (C34/C35), nicht bestückt.
- ~~Display-VCC schaltbar über P-FET~~: ersetzt durch RES. Das SH1106 bleibt ohne harten Reset.
- [x] **Layout: JP1/JP2 direkt an J4.**
- [ ] **Mechanik:** Display und Patch-Antenne auf der Deckelseite. Dome im Deckel ca. 14 mm (Höhen unter „Layout Rev 2“). Deckel in zwei Varianten oder großes Fenster mit Einlegerahmen für das 1,3". Das Display stützt sich am Deckel ab, damit die Buchse nicht allein trägt.
- Firmware: `sh1106.c` zu einem allgemeinen OLED-Treiber mit Variantentabelle (Adresse, Spalten-Offset 2/0, Init-Folge). Beim Start RES-Puls, dann 0x3D, dann 0x3C prüfen.

## GPS L76K auf der Platine

- [x] **U9 L76K:** VCC an 3V3 (2,7–3,4 V, 29 mA), C36/C37. V_BCKP wie bisher über U7 aus dem Akku. UART an IO17/IO18, 1PPS an IO10 und an TP9. SET offen (GPS + BeiDou), RESET und WAKEUP offen (intern hochgezogen), ANTON und VDD_RF offen.
- [x] **Antenne:** Pi-Anpassung nach Quectel-Referenz, R56 0 Ω, C38/C39 nicht bestückt. AE1 ist eine passive Patch-Antenne 1575 MHz, 25 × 25 × 4 mm, mit einem Stift.
- [x] Der GPS-Anschluss J5 und die externe GPS-Platine entfallen.
- [ ] **Footprint:** `RF_GPS:Quectel_L76` gegen das Land Pattern im L76K Hardware Design prüfen.
- [x] **AE1-Footprint** `YARC:Patch_25x25_1Pin` angelegt (Projektbibliothek `kicad/lib/YARC.pretty`). [ ] Lage des Speisestifts gegen das Datenblatt der gekauften Antenne prüfen (angenommen: Mitte).
- [x] **Layout:** RF-Weg U9 Pin 11 → Pi-Glied R56/C38/C39 → Speisestift, ca. 3 mm. Unter dem Patch auf der Deckelseite (B) keine Leitungen, nur GND-Fläche. Auf F laufen dort Leitungen, die GND-Fläche ist also nicht durchgehend. Patch unten rechts, ESP-Antenne unten links, beide weg vom Display.

## 3,3 V

- [x] **C25 22 µF / 1206** zusätzlich am Ausgang des LDO, wie bei Rev 1 nachgerüstet.

## Status-LEDs

- [x] **D8 grün „aktiv“** an IO47 (R46 1 kΩ, ca. 1,2 mA), **D9 rot „Störung“** an IO48 (R47 1 kΩ).
- [x] **Grün = gelbgrün KT-0603YG (C2289, Vf ca. 2 V)** für D8 (D2 ist jetzt die seitliche APA1606SGC, ebenfalls gelbgrün mit ca. 2 V). Die zuerst gewählte smaragdgrüne LED (C72043) hat Vf 3,3 V: An einem 3,3-V-GPIO leuchtet sie kaum, und STDBY (IO38) läge über die LED bei nur ca. 2,2–2,7 V, also unter der sicheren High-Schwelle (2,5 V).
- [x] **Lade-LEDs D1/D2** als seitlich leuchtende SMD-LEDs Kingbright APA1606 (1,6 × 0,6 mm): D1 rot APA1606SURCK (LCSC C3034753, Vf 1,95 V), D2 grün APA1606SGC (LCSC C5564475). Sie leuchten durch ein Loch in der Gehäusewand. 0603-LEDs leuchten nach oben und wären von außen nicht zu sehen.
- [x] **Layout:** D1/D2 an der Kante x = 0 neben USB-C. D8/D9 auf F im oberen Streifen (x 21–39, y 4,5–8). Entschieden am 06.12.2026: Sie bleiben dort als Service-LEDs, nur bei geöffneter Box sichtbar.
- [ ] Lagerbestand von C3034753 und C5564475 vor der Bestellung prüfen (Extended).

## GPIO-Belegung Rev 2

| GPIO | Funktion | | GPIO | Funktion |
|---|---|---|---|---|
| IO1 | VSYS_ADC | | IO14 | Piezo |
| IO2 | VBUS_ADC | | IO15 | PWR_HOLD |
| IO4 | VBAT_ADC (neu) | | IO16 | BTN_SENSE |
| IO5 / IO6 | Endschalter zu / offen (neu) | | IO17 / IO18 | GPS RX / TX |
| IO7 | CHRG (neu) | | IO21 | Taster-LED |
| IO8 / IO9 | I²C SDA / SCL | | IO38 | STDBY (neu) |
| IO10 | GPS 1PPS | | IO39 | CHG_OFF (neu) |
| IO11 | DISP_RES (neu) | | IO47 / IO48 | LED aktiv / Störung (neu) |
| IO12 / IO13 | Motor IN1 / IN2 (statt Servo-PWM / Boost-EN) | | IO40 / IO41 | Servo Freigabe / Signal (neu, 06.12.) |
| | | | Reserve | IO42 |

Die Pins IO38–IO42 sind beim WROOM-1-N16R8 frei. Die JTAG-Funktion auf IO39–IO42 wird nicht gebraucht, weil der ESP über USB (IO19/20) geflasht wird.

## Layout Rev 2 (06.12.2026, ersetzt den Stand vom 05.12.)

**Grundidee:** Das Display steckt ohne Kabel direkt auf der Buchse J4 und liegt flach über der Platine (Deckelseite B). Die Platine liegt quer im freien Feld des Deckels neben der Mechanik. USB-C und die seitlich leuchtenden Lade-LEDs sitzen an der Kante zur rechten Gehäusewand. Die Stecker für Taster und Motor liegen an der freien Seite zur Mechanik.

**Platine:** 80 × 65 mm, 2 Lagen, 1,6 mm. Renderings: `Rev2_Platine_F.png`, `Rev2_Platine_B_Deckelseite.png`.

**Koordinaten:** Ursprung links oben, Blick auf die Bestückungsseite F, x nach rechts, y nach unten, in mm. F zeigt ins Gehäuse und wird von JLC bestückt. B liegt am Deckel.
**Umrechnung ins Gehäuse** (`Box/solidcraft/gehaeuse.json`, Draufsicht): X = 146 − x, Y = 96,5 − y. Damit liegt die Platine bei X 66–146, Y 31,5–96,5. Die Kante x = 0 liegt an der rechten Wand (innen X 147,5), die Kante y = 0 zum Scharnier.

| Teil | Platine (x / y) | Gehäuse (X / Y) | Seite | Bemerkung |
|---|---|---|---|---|
| Befestigungslöcher H1–H4 | (64 / 3,5), (64 / 34,5), (26 / 61,5), (50 / 61,5) | (82 / 93), (82 / 62), (120 / 35), (96 / 35) | – | M3, Bohrung 3,2 mm. Die Ecke an USB/LEDs hat kein Loch: Im Gehäuse dort eine Stütze hinter der Buchse vorsehen |
| USB-C J1 | Kante x = 0, Mitte y = 31,4 | rechte Wand, Y 65,1 | F | Öffnung zeigt zur Wand |
| Lade-LEDs D1 rot / D2 grün | Kante x = 0, y 2,5 / 5,8 | rechte Wand, Y 94,0 / 90,7 | F | APA1606, leuchten seitlich durch die Wand |
| Display-Buchse J4 | Pin 1 bei (37,62 / 3,0), Pins nach −x bis x 22,38 | Reihe Y 93,5, X 108,4 (Pin 1) bis 123,6 | B | Display steckt direkt auf, Feld x 0–60, y 0–37,5 ohne Bauteile auf B |
| Motor-Stecker J6 (XH 5-polig) | x 77, y 3,0–13,0 | X 69, Y 93,5–83,5 | F | Kante zur Mechanik |
| Taster-Stecker J3 (XH 4-polig) | x 77, y 19,0–26,5 | X 69, Y 77,5–70 | F | Kante zur Mechanik |
| Servo-Stiftleiste J7 (3-polig RM 2,54) | x 77, y 31,35–36,43 | X 69, Y 65,2–60,1 | F | Kante zur Mechanik, unter J3 |
| Akkuhalter BT1 | Pin 1 (Plus) bei (4 / 17), Körper x 1,2–58,8, y 8,3–25,7 | unter dem Display | F | |
| ESP32-S3 U5 | Mitte (12 / 52,05), Antenne nach +y | Antenne X 125–143, Y 31,5–38 | F | Antennenbereich x 2–22, y 58,4–65 kupferfrei auf beiden Lagen, zeigt in die freie vordere rechte Ecke |
| Patch-Antenne AE1 | Mitte (66,5 / 51,5), 25 × 25 mm | Mitte (79,5 / 45) | B | GND-Fläche darunter, keine Leitungen auf B |
| GPS U9 | (70,8 / 44,3) | – | F | RF-Weg zum Speisestift ca. 3 mm |
| Taster BOOT SW2 / RESET SW1 | (34 / 61), (42 / 61) | (112 / 35,5), (104 / 35,5) | F | Unterkante |

**Display-Module über J4** (Schätzung, mit den gekauften Modulen nachmessen):
- 1,3" SH1106, mittig über Pin 1–4: Modul ca. X 94,5–129,9, Y 62,6–96, Fenster ca. X 95,7–128,7, Y 71,5–90,5.
- 2,42" SSD1309, Stiftleiste mittig angenommen: Modul ca. X 86–146, Y 59–96. Lage der Stiftleiste am Modul prüfen.

**Höhen (Schätzung, nachmessen):** Buchse J4 8,5 mm + Stiftleisten-Abstandhalter 2,5 mm + Modul 1,6 mm + Glas ca. 1,7 mm: Die Unterseite B liegt ca. 14 mm unter der Deckel-Innenfläche (Dome ca. 14 mm statt 4 mm). Die Bestückungsseite F liegt bei ca. Z 51,6, die USB-Mitte bei ca. Z 50. Der Akkuhalter (ca. 15 mm hoch) reicht dann bis ca. Z 36,6: Das kollidiert mit der Abdeckplatte (Z 38,6–40,1) und der Deckeltrennung bei Z 38. Abhilfe: Deckel ca. 3–4 mm tiefer, oder eine flache Buchse für J4.

**Routing:** Freerouting über `tools/run_pcb.sh --route`. Signale 0,2 mm, Versorgung 0,5 mm, Motor 0,3 mm, Abstand 0,15 mm, Vias 0,6/0,3 mm. GND wird als Leiterbahn mitgeroutet und danach auf beiden Lagen mit Fläche gefüllt. Bei einer reinen B-Ebene zerfiel die Masse in getrennte Inseln (u. a. ESP und USB). Danach folgen Stitching-Vias und `tools/fix_clearance.py`. Es verschmälert knappe Ecken und entfernt lose Vias und Stummel. `tools/gen_pcb.py --silk-neu <Platine>` erneuert den Bestückungsdruck ohne neues Routing.
Bei gleicher Eingabe liefert Freerouting dasselbe Ergebnis. Jede Änderung an der Platzierung kann das Routing aber deutlich verändern: Danach immer den DRC prüfen.
Stand 06.12.2026 (mit J7): Freerouting ließ an Q10 einen Knick der Leitung CHG_OFF mit 0,134 mm Abstand zu Pad 2. Dieser Knick ist von Hand um 0,02 mm verschoben. Nach einem neuen Routing prüft der DRC diese Stelle wieder.

## Hinweise aus der Prüfung (05.12.2026)

- **Lade-Status lesen:** IO7/IO38 ohne internen Pull-up betreiben. Mit internem Pull-up (ca. 45 kΩ) und 100 kΩ in Reihe käme „Low“ nur auf ca. 2,3 V. Ohne USB lesen beide Low, deshalb zuerst VBUS_ADC prüfen.
- **VBAT_ADC:** Quellwiderstand 500 kΩ, gepuffert durch C24. Der Leckstrom des Pins ergibt einige 10 mV Fehler: in der Firmware einmal gegen ein Messgerät abgleichen.
- **Verpolschutz:** bei der Inbetriebnahme mit verkehrt eingelegter Zelle und strombegrenztem Netzteil am USB prüfen.
- **DRV8837:** nSLEEP liegt fest an 3V3, der Treiber ist bei eingeschalteter Box immer aktiv (Ruhestrom im Bereich einiger 100 µA). Optional nSLEEP an IO40 legen, falls der Deep-Sleep bei eingeschalteter Box sparsam sein soll.
- **Notkontakt (Notöffnung):** Die 2-polige Buchse sitzt im Deckel bei X 101 / Y 13, außerhalb der Platine, und ist direkt am Motor parallel angelötet, nicht über die Platine. Zwei AA-Zellen am Notkontakt speisen über die Body-Dioden des DRV8837 auch SYS_SW (ca. 2,3 V). Die Elektronik läuft dabei teilweise an, das schadet nicht. Der Motor läuft trotzdem, aber ohne Endschalter-Abschaltung. Bei der Inbetriebnahme einmal prüfen.
- **Anlaufstrom N20:** C17 100 µF an SYS_SW puffert den Anlauf. Sackt der 3,3-V-Regler beim Blockieren ab, in der Firmware den Motor sanft anfahren (PWM-Rampe).

## Bestückungsdruck

- [x] Copyright „© 2026 yarc.de“ auf der Deckelseite (passt zur Lizenz im Repo YARC2).
- [x] Bauteilnamen der Kleinteile (R, C, D, Q, U …) stehen nur in der Bestückungszeichnung (F.Fab), nicht im Druck: Bei 0603 auf dieser Dichte passen sie nicht neben die Bauteile. Im Druck stehen die Steckerbelegungen (J4, J3, J6 auf der Deckelseite), BOOT/RESET und USB-HALT.

## Vor der Bestellung prüfen

- Geprüft am 05.12.2026: DRV8837DSGR C39159 (Extended), L76KB-A58 C2916234 (Extended), R 3,3 kΩ 0805 C26010 (Basic), R 0 Ω 0402 C17168 (Basic), LED rot KT-0603R C2286 (Basic), LED gelbgrün KT-0603YG C2289 (Extended).
- Neu: 3 Extended-Teile (DRV8837, L76K, LED gelbgrün). Weggefallen: 2 Extended-Teile (LMR62421, Spule SWPA6045S). Der Aufschlag steigt um ca. 3 $ je Bestellung. Eine grüne 0603-LED als Basic-Teil gibt es bei JLC derzeit nicht.
