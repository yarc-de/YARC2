# YARC 2.0 – Test-App (Platinen-Inbetriebnahme)

ESP-IDF v6.0.2, Ziel `esp32s3` (ESP32-S3-WROOM-1-N16R8). Pinbelegung zentral in `main/board.h`.

| Test | Status |
|---|---|
| 1. Display (SH1106, I²C IO8/IO9) | bestanden |
| 2. Servo (J2, PWM IO12, 5 V über IO13) | bestanden (Rev 1: I²C nur bei ausgeschalteten 5 V) |
| 3. 5V schalten (Messhilfe) | – |
| 4. Piezo (BZ1, IO14) | bestanden |
| 5. Taster / Ausschalten (J3, IO16, LED IO21, POWER_HOLD IO15) | bestanden |
| 6. GPS (J5, UART1 IO17/IO18, PPS IO10) | bestanden (NEO-6M) |

## Vor dem ersten Einschalten

1. **Jumper JP3 stecken** (Stiftleiste „USB-Halt“). Dann hält USB das Gerät eingeschaltet, auch während Reset und Download-Modus.
   Ohne JP3 und ohne angeschlossenen Haupttaster lässt sich die Platine nicht einschalten.
2. **Lötbrücken JP1/JP2** müssen zur Pinfolge des OLED-Moduls passen (VCC/GND). Pad 2 (Mitte) geht an den Display-Pin. Modul **VCC-GND-SCL-SDA**: JP1 und JP2 je **2–3**. Modul **GND-VCC-SCL-SDA**: JP1 und JP2 je **1–2**.
3. Akku einlegen oder nicht – mit JP3 versorgt USB die Platine auch ohne Akku.
4. Optional vor dem ersten Stecken: 3,3 V an TP5 messen.
5. **Nacharbeit Rev 1 (Pflicht für den Servo):**
   - **R18** sauber verlöten. Bei der ersten Platine hatte er keinen Kontakt, das Gate von Q6 hing dadurch offen. Eingesetzt ist jetzt 47 kΩ.
   - **1 kΩ parallel zu C13.** Ohne ihn bleibt der Eingang des Wandlers bei abgeschalteten 5 V auf ca. 1,9 V. Mit angestecktem Servo läuft U6 dann in Stößen weiter, und das Display zeigt Pixelmüll.
   - Optional: 10–22 µF an TP5.

## Bauen und Aufspielen

ESP-IDF-Umgebung im Terminal aktivieren (einmal je Terminal):

```bash
. ~/.espressif/tools/activate_idf_v6.0.2.sh
```

In das Projekt wechseln:

```bash
cd ~/Projekte/"YARC 2.0"/Box/firmware/yarc_testapp
```

USB-C-Kabel (mit Datenleitungen) anstecken und den Port suchen. Der ESP32-S3 meldet sich über seinen nativen USB-Port als `/dev/cu.usbmodem…`:

```bash
ls /dev/cu.usbmodem*
```

Bauen, flashen, Konsole öffnen (Port ggf. anpassen; Beenden der Konsole mit `Ctrl+]`):

```bash
idf.py -p /dev/cu.usbmodem101 flash monitor
```

### Erstes Flashen einer neuen Platine

Ein fabrikneuer ESP32-S3 startet normalerweise direkt in den Download-Modus bzw. meldet sich über USB-Serial/JTAG, und `idf.py flash` funktioniert ohne Tastendruck.
Falls **kein `/dev/cu.usbmodem…` erscheint** oder das Flashen mit „No serial data received“ abbricht:

1. **BOOT (SW2)** gedrückt halten
2. **RESET (SW1)** kurz drücken
3. BOOT loslassen → ROM-Download-Modus, der Port erscheint
4. `idf.py -p … flash` erneut ausführen
5. Danach einmal RESET drücken, damit die neue Firmware startet (im ROM-Download-Modus gibt es keinen automatischen Reset in die App)

Das funktioniert nur mit gestecktem JP3 (oder gedrücktem Haupttaster), weil sonst die Versorgung während des Resets abfällt.

## Abschaltautomatik (immer aktiv)

Läuft als eigene Task, also im Menü und in jedem Test:

| Auslöser | Bedingung | Verhalten |
|---|---|---|
| **Haupttaster ≥ 2 s halten, dann loslassen** | immer | nach 2 s Ton, beim Loslassen Ausschalten |
| **Keine Bedienung für 5 min** (BOOT oder Haupttaster) | nur am Akku | 30 s vorher zwei Warntöne, jeder Tastendruck setzt die Zeit zurück |
| **VSYS < 3,4 V für 10 s am Stück** | nur am Akku | Ausschalten („Akku leer“) |

Ausschalten: Servo aus, Abschaltton, „Aus“ mit Grund, Display aus, POWER_HOLD LOW. Ohne USB folgt ein Deep Sleep ohne Wecker, das Gerät geht aus. Mit USB und JP3 bleibt es an, nach 3 s übernimmt die Firmware die Selbsthaltung wieder. Werte in `main/power_mgr.c` (`AUTO_OFF_MS`, `LOWBAT_MV`).

## Bedienung: Testmenü

Nach dem Start erscheint ein Menü mit allen Tests und unten der aktuellen Spannung (VSYS) sowie „USB“ oder „Akku“.
Bedient wird mit dem **BOOT-Taster (SW2)**:

- **kurz** drücken: nächster Eintrag / im Test: weiter
- **lang** (≥ 0,8 s): Test starten / im Test: zurück ins Menü

## Test 1: Display

9 Prüfbilder à ca. 4 s. Was jeweils zu prüfen ist, steht in der Konsole.

| Bild | Prüfen | Bei Fehler |
|---|---|---|
| 1 Alle Pixel an | keine dunklen Pixel/Zeilen | Modul defekt |
| 2 Alle Pixel aus | keine hängenden hellen Pixel | Modul defekt |
| 3 Rahmen | 1-px-Rahmen an allen 4 Kanten sichtbar | `COLUMN_OFFSET` in `main/sh1106.c` (0 statt 2) |
| 4 Ausrichtung | „OBEN LINKS“ oben links, lesbar | gespiegelt: `0xA1`↔`0xA0`, auf dem Kopf: `0xC8`↔`0xC0` |
| 5 Schachbrett + invertiert | sauberes Muster | I²C-Störungen, Lötstellen J4 |
| 6 Zeichensatz | alle Zeichen, Umlaute | – |
| 7 Große Schrift | mittig | – |
| 8 Kontrast | stufenlos dunkel → hell | – |
| 9 Animation | flüssig, Bildrate im Log (erwartet ~25–35 fps bei 400 kHz) | Pull-ups R27/R28 prüfen |

Zum Schluss eine Zusammenfassung (Adresse, Bildrate, Anzahl I²C-Fehler). BOOT kurz startet einen neuen Durchlauf.

Findet der I²C-Scan kein Gerät, nennt die Konsole die wahrscheinlichen Ursachen und versucht es alle 3 s erneut.

## Test 2: Servo

Servo an **J2**: braun = Pin 1 (GND), rot = Pin 2 (+5 V), orange = Pin 3 (Signal). Akku einlegen, der Servo zieht beim Anlaufen kurz bis zu 700 mA.

Jede Bewegung läuft wie im Konzept (Abschnitt 9) beschrieben: 5-V-Boost an, 20 ms warten, höchstens 0,6 s PWM, dann PWM aus, IO12 LOW, 5 V aus. Während der Bewegung wird VSYS gemessen. Fällt sie unter 3,2 V, wird abgebrochen.

| Schritt | Position | Prüfen |
|---|---|---|
| 1 | Mitte 1500 µs | fährt in die Mitte (beim ersten Mal evtl. Sprung) |
| 2 | 1000 µs | dreht ca. 45° in eine Richtung |
| 3 | 2000 µs | dreht ca. 90° in die andere Richtung |
| 4 | Mitte | zurück |
| 5 | Schwenk 1000 → 2000 µs | gleichmäßig, ohne Ruckeln |
| 6 | Mitte | danach stromlos: kein Brummen, Servo lässt sich von Hand drehen |
| 7 | 600 µs | fast ganz in eine Endlage, kein Brummen am Anschlag |
| 8 | 2400 µs | ganzer Weg in einem Zug: höchster Strom, Display/USB beobachten |
| 9 | 600 µs | ganzer Weg zurück |
| 10 | Mitte | zurück |

Display und Konsole zeigen je Bewegung VSYS vorher und das Minimum während der Bewegung. Ein Einbruch von einigen 100 mV ist normal, am USB weniger als am Akku.
Danach folgt ein **Handbetrieb**: BOOT kurz fährt die nächste Position an (600, 2400, 600, 1500, 1000, 2000 µs).

**Rev 1:** Läuft der 5-V-Wandler, stört er I²C (Layout). Die Firmware schaltet die 5 V deshalb nach jeder Bewegung ab, wartet 0,4 s und sendet vor jedem Bild die Display-Einstellungen neu. Vereinzelte Bildfehler sind möglich und verschwinden mit dem nächsten Bild.

Bewegt sich nichts: Steckrichtung J2 prüfen, +5 V an TP9 während der Bewegung messen (Boost U6).

## Test 4: Piezo

BZ1 (Murata PKMCS0909E4000) wird über IO14 und einen N-FET mit einem Rechteck angesteuert. Der Piezo ist auf **4 kHz** abgestimmt und dort am lautesten. Unter ca. 2 kHz wird er sehr leise. BOOT kurz spielt das nächste Signal, lang geht zurück ins Menü.

| Signal | Prüfen |
|---|---|
| 1 4 kHz, 1 s | deutlich laut |
| 2 Sweep 0,5–8 kHz | Lautstärke steigt zur Mitte, Maximum um 4 kHz |
| 3 1–6 kHz in Stufen | 6 unterscheidbare Töne |
| 4 Lautstärke (Tastverhältnis 50/25/10/5/2 %) | wird hörbar leiser |
| 5 Bedientöne | Klick, Piep, Doppelpiep, Erfolg, Fehler |
| 6 Sirene | gleichmäßig auf und ab |
| 7 Tonleiter C7–C8 | saubere Töne |

Kein Ton: IO14 am Oszi messen (Rechteck 3,3 V), dann am Drain des N-FET.

## Test 5: Taster / Aus

Haupttaster an **J3**. Ohne Taster: Pin 1 (BTN) kurz mit Pin 2 (GND) brücken.

| Aktion | Erwartung |
|---|---|
| Haupttaster kurz | Klick-Ton, „GEDRÜCKT“, Zähler und Dauer in ms |
| Haupttaster halten | Fortschrittsbalken; nach 2 s Ton und „Loslassen = Aus“ |
| Loslassen nach ≥ 2 s | Ausschalten über die Abschaltautomatik (s. oben) |
| Danach Haupttaster kurz | Gerät startet wieder (am Akku) |
| BOOT kurz | LED-Ring: aus / an / folgt Taster / blinkt / atmet |

War der Taster beim Start noch gedrückt (Einschalten), wird dieser Druck ignoriert, bis er losgelassen ist.

**Selbsthaltung nach Reset-Grund** (Konzept 9.3): Nach einem Brownout setzt schon der Bootloader-Hook POWER_HOLD nicht. Sonst würde ein Brownout beim Abschalten das Gerät gleich wieder einschalten. Ohne USB geht der ESP nach POWER_HOLD LOW in den Deep Sleep ohne Wecker, wie im Konzept vorgesehen.

## Test 6: GPS

Modul an **J5**. Die Netze sind aus Sicht des GPS benannt, also RX an RX und TX an TX:

| J5 | Netz | NEO-6M |
|---|---|---|
| 1 | +3V3 | VCC |
| 2 | GND | GND |
| 3 | GPS_RX (ESP TX IO17) | RX |
| 4 | GPS_TX (ESP RX IO18) | TX |
| 5 | V_BCKP | – (nur Module mit Backup-Pin) |
| 6 | PPS (IO10) | PPS, optional |

Ablauf: Der Test sucht die Baudrate (9600, 38400, 4800, 115200 …). Erkannt ist sie, sobald gültige NMEA-Sätze mit korrekter Prüfsumme ankommen. Danach zeigt er drei Seiten, BOOT kurz blättert weiter:

1. **Übersicht:** Fix (kein/2D/3D), Satelliten benutzt/sichtbar, Position, UTC-Zeit, Zeit bis zum ersten Fix (TTFF), HDOP, Höhe, Anzahl PPS-Pulse (`*` = Puls in der letzten Sekunde)
2. **Satelliten:** Signalstärke je Satellit als Balken (0–50 dB-Hz)
3. **Rohdaten:** zuletzt empfangener NMEA-Satz, Zähler gültige und fehlerhafte Sätze

Hinweise: Beim ersten Start (Kaltstart) braucht ein NEO-6M **im Freien oder am Fenster 30 s bis einige Minuten**. In Innenräumen bekommt er oft keinen Fix. Ohne Backup-Batterie startet das Modul jedes Mal kalt. Die LED auf dem Modul blinkt, sobald es einen Fix hat.
Kommen keine Daten: VCC/GND prüfen (LED am Modul an?), dann RX und TX tauschen. „Daten, aber kein gültiges NMEA“ im Log heißt: falsche Baudrate oder gestörte Leitung.

## Hinweise zur Hardware-Logik in dieser App

- **POWER_HOLD (IO15)** wird schon im Bootloader-Hook (`bootloader_components/power_hold`) auf HIGH gesetzt, danach von der App übernommen. Nach einem Brownout setzt der Hook ihn nicht (s. Test 5).
- Servo-Zweig wird beim Start sicher ausgeschaltet: `SERVO_EN` (IO13) LOW, `SERVO_PWM` (IO12) LOW.
- PSRAM-Speichertest ist abgeschaltet (`sdkconfig.defaults`), damit der Start schnell genug für die Selbsthaltung ist.
