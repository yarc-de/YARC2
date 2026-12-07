# YARC 2.0 – Box-Firmware

ESP-IDF v6.0.2, C++, Ziel `esp32s3` (ESP32-S3-WROOM-1-N16R8). Grundlage: [Firmware-Konzept](../../docs/Firmware-Konzept.md) und [Architektur](../../docs/Architektur.md).

**Stand: Schritt 5c (Bluetooth komplett auf Firmware-Seite: Kopplung, Parameter, Protokoll, Servo, Abenteuer übertragen, Simulation).** Das Abenteuer kommt per Bluetooth und liegt auf LittleFS. Ohne Abenteuer zeigt die Box „Kein Abenteuer geladen“; das Test-Abenteuer für die GPS-Simulation installiert der Konsolenbefehl `testadv`. Die Box spielt ein fest eingebautes Test-Abenteuer: Startnachricht, GPS-Messung mit Mittelung, Auswertung, Töne und LED-Ring, Schloss mit Servo (Öffnen am Ende, Verriegeln mit Countdown) und Rettungscode. Spielstand, Parameter und Schlossstatus bleiben über das Ausschalten erhalten (NVS), jede Messung landet im Protokoll (LittleFS). Das GPS ist vorerst simuliert und lässt sich über die USB-Konsole steuern. Bluetooth folgt in Schritt 5.

## Aufbau

```
yarc_box/
├── partitions.csv              Partitionstabelle 16 MB (Firmware-Konzept 7.1)
├── sdkconfig.defaults          Grundeinstellungen (PSRAM, Konsole, Coredump …)
├── bootloader_components/
│   └── power_hold/             Bootloader-Hook: POWER_HOLD früh auf HIGH
├── fonts/                      BDF-Quellen der Pixelschriften (Lizenzen: fonts/README.md)
├── texts/box_texts.tsv         Display-Texte in 5 Sprachen (eine Quelle für App und Firmware)
├── tools/                      gen_fonts.py, gen_texts.py (Generatoren, laufen auf dem Mac)
├── test/host/                  Unit-Tests der Spiellogik (Mac, ohne ESP-IDF)
├── components/
│   └── drivers/                sh1106, Pixelschriften (pixel_fonts.c erzeugt), utf8.hpp
└── main/
    ├── main.cpp                Start: Selbsthaltung, Teile anlegen, Ablauf starten
    ├── core/                   Spiellogik ohne ESP-IDF: GameEngine, GameTexts, Adventure,
    │                           GameState, DistanceFormat, TimeFormat, GeoMath,
    │                           RescueCodeInput, NmeaParser, GpsMeasurement,
    │                           AdventureId, LogEntry,
    │                           TextCatalog, box_texts.hpp (erzeugt)
    ├── hal/                    Hardware: board, PowerHw, Display, Buzzer, LedRing, Gps, Servo,
    │                           MainButton, BootButton, EventQueue, Debouncer
    ├── services/               PowerManager, Params, Storage (NVS), ActivityLog (LittleFS),
    │                           LockController
    └── app/                    BoxController (Ablauf-Task), Screens, TestAdventure,
                                DebugConsole (Befehle über USB)
```

Die Schichten und ihre Regeln stehen in der Architektur (Abschnitt 1). Kurz: Höhere Schichten nutzen nur tiefere. Meldungen nach oben laufen als Event in die eine Queue, die nur der BoxController liest.

## Bauen und Aufspielen

ESP-IDF-Umgebung aktivieren (einmal je Terminal):

```bash
. ~/.espressif/tools/activate_idf_v6.0.2.sh
```

```bash
cd ~/Projekte/"YARC 2.0"/Box/firmware/yarc_box
```

```bash
idf.py build
```

```bash
idf.py -p /dev/cu.usbmodem101 flash monitor
```

Vor dem ersten Flashen einer Platine gelten dieselben Hinweise wie für die [Test-App](../yarc_testapp/README.md) (JP3, Nacharbeit Rev 1, BOOT/RESET bei neuer Platine).

## Schriften und Texte erzeugen

Erzeugte Dateien nicht von Hand ändern. Nach Änderungen an `texts/box_texts.tsv` bzw. `fonts/`:

```bash
python3 tools/gen_texts.py
```

```bash
python3 tools/gen_fonts.py
```

`gen_texts.py` prüft jede Zeile: höchstens 16 Zeichen mit eingesetzten Werten (Platzhalter zählen 2, Entfernungen 8 bzw. 7 mit „ca.“, siehe `VALUE_WIDTH`), gleiche Platzhalter in allen Sprachen, nur Zeichen aus dem Zeichenvorrat der Box. Für die App zusätzlich `--dart <Pfad>/App/app/lib/core/box_texts.dart` (nur Spieltexte und `boxCharset`).

## Speicher

| Was | Wo | Wann geschrieben |
|---|---|---|
| Parameter | NVS, Blob `params` | erster Start (Standardwerte), später bei Änderung per App |
| Spielstand | NVS, Blob `game` mit Kennung des Abenteuers | nach jedem gezählten Versuch, erreichten Wegpunkt, Neustart. Gehört er zu einem anderen Abenteuer, beginnt das Spiel neu |
| Protokoll | LittleFS `/data/log.bin`, 200 × 32 Byte | jede Auswertung und jede gescheiterte Messung |

LittleFS kommt als Komponente `joltwallet/littlefs` über den Component Manager (`main/idf_component.yml`, Stand in `dependencies.lock`). Beim ersten Start wird die Partition `storage` formatiert. Alles löschen (Werkszustand):

```bash
idf.py -p /dev/cu.usbmodem101 erase-flash flash
```

## Bluetooth testen (Mac)

Werkzeug `tools/yarc_ble.py` (BLE-Protokoll: `docs/BLE-Protokoll.md`). Einmal einrichten:

```bash
python3 -m venv tools/.venv && tools/.venv/bin/pip install bleak
```

**Im macOS-Terminal** aufrufen, nicht aus Claude heraus: Das Programm braucht die Bluetooth-Freigabe der App, in der es läuft (Terminal fragt beim ersten Mal). Box mit ≥ 3 s gehaltenem Haupttaster einschalten (oder Konsolenbefehl `ble`), dann innerhalb von 60 s:

```bash
tools/.venv/bin/python tools/yarc_ble.py info
```

Am bequemsten ist `shell`: eine Verbindung, beliebig viele Befehle. Befehle: `info`, `status`, `config`, `set brightness=40 language=fr …`, `log [von] [anzahl]`, `gps [s]`, `servo <µs>`, `servosave closed|open <µs>`, `servotest`, `servoend`, `test display|buzzer|led`, `adv send tools/beispiel_abenteuer.json`, `adv read`, `sim <lat> <lon> show|play`, `trigger`, `simend`, `lock continue|restart`, `cancel`, `open`, `release`, `reboot`, `watch`, `raw '{"cmd":"…"}'`. Nach jedem Befehl trennt das Werkzeug, die Box schaltet Bluetooth dann aus. Beim ersten Verbinden fragt macOS nach der PIN auf dem Display, danach ist der Mac Besitzer (`release` gibt die Box wieder frei).

## Spiellogik testen (Mac)

Die Regeln in `main/core` sind dieselben wie in der App (`game.dart`, `distance.dart`): Entfernungsstufen, Zeitfenster, Versuche und Sperre, 50-m-Regel, autoNext, Rettungscode, Simulation und „vom Besitzer geöffnet“. Die Tests brauchen nur CMake und den Compiler von Xcode:

```bash
cmake -S test/host -B build-host
```

```bash
cmake --build build-host && ./build-host/core_tests
```

## Verhalten (Stand Schritt 4)

| Aktion | Erwartung |
|---|---|
| Einschalten | „YARC 2.0“ mit Version (1,5 s), beim ersten Mal nach dem Flashen der Titel „YARC Testrunde am Dom“ (3 s), dann „Wegpunkt 1/3 – Finde den Dom“ (3 s) und die Messung |
| Messung | „Suche Satelliten …“, LED atmet. Darunter Satelliten/HDOP, „SIM“ und die Restzeit, beim Mitteln ein Balken (5 Positionen). Simuliert ca. 8 s |
| Ergebnis | Zeilen wie in der App, Ton „fern“ (≥ 500 m, ein Ton) bzw. „nah“ (zwei Töne), LED an. Fehler (zu früh, zu spät, GPS, gesperrt): absteigende Töne, LED Doppelblitz |
| Haupttaster kurz (Ergebnis steht) | neue Messung |
| Wegpunkt erreicht | „Erreicht“ mit Melodie (3,5 s), dann Startnachricht des nächsten Wegpunkts (3 s) und gleich dessen Entfernung (autoNext, zählt nicht) |
| Letzter Wegpunkt | Fanfare und Schlussnachricht, dann fährt der Servo auf. Danach zeigt jeder Druck „Box ist offen“ |
| **BOOT kurz** (oder `lock`) | Verriegeln: „Box verriegelt in 10 s … 1 s“, Ton je Sekunde, LED im Sekundentakt. Haupttaster kurz bricht ab. Bei 0 zwei Töne, Servo zu, „Box verriegelt“, dann Aus. War das Spiel geschafft, beginnt es neu (Wegpunkt 1, Protokoll leer), sonst geht es weiter. Unter 3,5 V am Akku: „Erst laden“ |
| Gesperrt (keine Versuche mehr) | „Keine Versuche mehr übrig“. Haupttaster kurz beginnt die Code-Eingabe: Anzahl kurzer Drücke = Ziffer (10 = 0), 1,5 s Pause schließt die Ziffer ab, langer Druck prüft. Test-Abenteuer: **1234**. Falsch → „Falscher Code“ |
| `open` (später App „Öffnen“) | Servo auf, „Vom Besitzer geöffnet“, nichts zählt. BOOT kurz verriegelt und setzt das Spiel fort |
| **BOOT 10 s halten** | Reset-Menü: „Besitzer löschen“ (Bluetooth-Kopplungen weg, Spiel bleibt), „Alles löschen“ (Werksreset, Neustart), „Abbrechen“. BOOT kurz = nächster Eintrag, Haupttaster kurz = ausführen, 20 s nichts = zurück |
| Haupttaster halten, Auto-Aus, Akku leer | wie in Schritt 2. Während Messung und Startbildern läuft kein Auto-Aus |
| Ausschalten und wieder ein | Spiel geht beim gespeicherten Wegpunkt mit den gezählten Versuchen weiter. Der Titel erscheint nur beim allerersten Start. Das Testskript springt zum passenden Schritt, die Sim-Uhr beginnt wieder um 15:00 |

### Testskript (GPS-Simulation)

Jede Messung nimmt den nächsten Schritt; das Ergebnis steht im Log (`box: Auswertung …`).

| Druck | simulierte Position | Anzeige |
|---|---|---|
| 1 (nach dem Einschalten) | 2,6 km vor Wegpunkt 1, 15:00 Uhr | Noch ca. 3 km |
| 2 | 350 m | Noch 350 m |
| 3 | 330 m (20 m neben Druck 2) | Noch 330 m, **zählt nicht** (50-m-Regel) |
| 4 | 10 m | Erreicht! Gut gemacht! Auf zum Turm → Wegpunkt 2/3 Noch 990 m, ab 16:00 Uhr, Versuche: 3 |
| 5 | am Turm, 15:30 Uhr | Richtiger Ort! Aber zu früh. ab 16:00 Uhr |
| 6 | 600 m, 16:30 Uhr | Noch 600 m, bis 18:00 Uhr, Versuche: 2 |
| 7 | 150 m | Noch 150 m, bis 18:00 Uhr, Versuche: 1 |
| 8 | 40 m | Erreicht! Weiter: WP 3/3 → Noch 960 m |
| 9 | 5 m vor dem Schatz | Der Schatz ist dein! |

### Befehle in der Konsole (`idf.py monitor`)

| Befehl | Wirkung |
|---|---|
| `help` | alle Befehle |
| `sim` | Stand: GPS-Quelle, Qualität, Sim-Zeit, letzter Fix, Skriptschritt, Koordinaten der Wegpunkte |
| `press` | wie ein kurzer Druck auf den Haupttaster |
| `testadv` | eingebautes Test-Abenteuer (Kölner Dom) speichern und aktivieren, Voraussetzung für das Testskript |
| `reset` | Spiel neu (Wegpunkt 1, Versuche 0), Skript von vorn, Protokoll leer |
| `state` | Spielstand und die letzten 20 Protokolleinträge ins Log |
| `lock` | wie BOOT kurz (Verriegeln mit Countdown) |
| `open` | wie „Öffnen“ in der App: Servo auf, vom Besitzer geöffnet |
| `service` | Service-Status ein/aus |
| `pos <wp> <m>` | Position m Meter nördlich von Wegpunkt wp, schaltet das Skript aus. Beispiel: `pos 2 300` |
| `latlon <lat> <lon>` | Position direkt, Skript aus |
| `time <HH:MM>` | Ortszeit der Simulation (Tag: 24.12.2026), z. B. `time 18:30` für „Zu spät“ an Wegpunkt 2 |
| `gps ok` / `gps bad` / `gps off` | gute Position / „GPS zu ungenau“ / „Kein GPS“ (nach 30 s) |
| `gps real` / `gps sim` | GPS-Modul an J5 bzw. Simulation |
| `script on` / `off` / `reset` | Skript an, aus, von vorn |

Sperre ausprobieren: `reset`, `pos 1 0`, `press` (Wegpunkt 1 erreicht), dann `pos 2 800`, `press`, `pos 2 500`, `press`, `pos 2 200`, `press`. An Wegpunkt 2 sind 3 Versuche erlaubt, danach „Keine Versuche mehr übrig“.

Service-Status (kleine Schrift, Deutsch): Version und Spannung (bzw. „USB“), Akku-Stufe, Reset-Grund, Sekunden bis Auto-Aus und Laufzeit, Tastenzähler, Box-Sprache, letztes Ereignis. Hinweise beim Halten und Ausschalten erscheinen in der Box-Sprache (große Schrift).
