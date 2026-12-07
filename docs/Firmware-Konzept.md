# YARC 2.0 – Firmware-Konzept

Stand: 28.11.2026, wird während der Entwicklung fortgeschrieben.
Grundlagen: [Hardware-Konzept](Konzept.md), App-Konzept Abschnitt 7 (Box verwalten), Test-App [`firmware/yarc_testapp`](../firmware/yarc_testapp).

## 1. Grundentscheidungen

| Thema | Entscheidung |
|---|---|
| Framework | ESP-IDF v6.0.2, Ziel `esp32s3` |
| Sprache | **C++** (schlanke Teilmenge: keine Exceptions, kein RTTI, keine dynamischen Container im Betrieb). Treiber aus der Test-App bleiben C und werden per `extern "C"` eingebunden |
| Bluetooth | BLE, Stack NimBLE |
| Datenformat zur App | CBOR, gleiches Schema wie das Abenteuer-JSON der App |

## 2. Bluetooth und Besitzer

Leitgedanke: **Es ist ein Spiel, keine Geldkassette.** Der Schutz soll verhindern, dass ein Spieler mit der App die Box öffnet. Gegen gezielte Angriffe muss er nicht bestehen.

### 2.1 Bluetooth aktivieren
- Bluetooth ist **normalerweise aus**.
- **Einschalten mit lang gehaltenem Haupttaster** (≥ 3 s, einstellbar) aktiviert Bluetooth. Der LED-Ring blinkt, das Display zeigt „Bluetooth an“.
- **Verbindet sich innerhalb von 60 s** (einstellbar) kein Besitzer-Handy, geht Bluetooth wieder aus. Die Box läuft dann normal weiter.
- Nach dem Trennen geht Bluetooth aus. Die normale Abschaltautomatik gilt weiter.

### 2.2 Besitzer
- Per Bluetooth kommuniziert **nur der Besitzer**. Fremde Handys werden abgewiesen.
- **Kein Besitzer** (Auslieferung oder nach Reset): Koppeln ist **immer möglich**. Die Box zeigt eine 6-stellige PIN auf dem Display, die in der App eingegeben wird (BLE-Passkey, Secure Connections). Das erste gekoppelte Handy wird Besitzer. Ohne Besitzer zeigt die Box beim Start kurz „Kein Besitzer“.
- **Ein wiedererkanntes Handy** (gespeicherte Kopplung) muss sich nicht erneut anmelden.
- **Einzelne Funktionen haben keinen eigenen Passwortschutz.** Der Besitzer darf alles, auch bei geschlossener Box: Status, GPS-Test, Display-, Piezo- und LED-Test, Servo bewegen und Endlagen einstellen, Parameter, Abenteuer übertragen, Protokoll lesen, Firmware-Update.
- **Besitzer wechseln** mit altem Handy: in der App „Box freigeben“. Danach hat die Box keinen Besitzer mehr.

### 2.3 Zurücksetzen ohne Besitzer-Handy
Der Servostatus „auf“ ist kein verlässliches Merkmal für „Box offen“, weil es keinen Reed-Kontakt gibt. Verlässlich ist dagegen der **BOOT-Taster (SW2) auf der Platine**: Er ist nur bei geöffneter Box erreichbar, regulär oder über die Notöffnung.

| Aktion | Bedienung | Wirkung |
|---|---|---|
| Besitzer löschen | BOOT **im Betrieb** 10 s halten → „Besitzer löschen?“ → Haupttaster bestätigt | Kopplung gelöscht, Abenteuer und Einstellungen bleiben |
| Werksreset | wie oben, Auswahl „Alles löschen“ | zusätzlich Abenteuer, Spielstand, Protokoll, Einstellungen |

Bedienung im Menü: BOOT kurz wählt den nächsten Eintrag („Besitzer löschen“ → „Alles löschen“ → „Abbrechen“), der Haupttaster kurz führt ihn aus. Ohne Eingabe schließt das Menü nach 20 s. Nach „Besitzer löschen“ muss das alte Handy die Box in seinen Bluetooth-Einstellungen vergessen.

BOOT darf **beim Einschalten nicht gedrückt** sein (Strapping-Pin: ROM-Download-Modus). Deshalb gilt das Halten nur im laufenden Betrieb.

## 3. Zustände und Abläufe (Entwurf)

### 3.1 Spielstand (bleibt über das Ausschalten erhalten)
| Spielstand | Bedeutung |
|---|---|
| **Leer** | kein Abenteuer geladen |
| **Bereit** | Abenteuer geladen, Wegpunkt *n* aktiv, Versuche gezählt, letzte gezählte Position gespeichert |
| **Gesperrt** | Versuche aufgebraucht, nur Rettungscode oder Besitzer hilft |
| **Geöffnet** | letzter Wegpunkt erreicht, Servo auf |

Gespeichert wird nach jedem gezählten Versuch und jedem erreichten Wegpunkt. So bleibt der Spielstand auch erhalten, wenn der Akku plötzlich leer ist.

### 3.2 Ablauf einer Sitzung (Einschalten bis Aus)
```
Einschalten (Taster)
 ├─ Taster ≥ 3 s gehalten → Bluetooth an (parallel, siehe 2.1)
 ├─ erstes Einschalten nach dem Laden → „YARC 2.0“ + Titel (3 s)
 ▼
Spielstand?
 ├─ Leer      → „Kein Abenteuer“ → Auto-Aus
 ├─ Gesperrt  → „Gesperrt“ (Rettungscode möglich) → Auto-Aus
 ├─ Geöffnet  → Schlussnachricht → Auto-Aus
 └─ Bereit    → Startnachricht des aktiven Wegpunkts
                 ▼
               GPS-Suche („Suche Satelliten…“, LED pulsiert)
                 ├─ kein brauchbarer Fix nach Zeit X → „Kein GPS“, zählt nicht → Auto-Aus
                 ▼
               Auswertung (UTC aus GPS)
                 ├─ zu früh im Radius → „Richtiger Ort, aber zu früh“, zählt nicht
                 ├─ zu spät           → „Zu spät“, zählt nicht, bleibt hängen
                 ├─ < 50 m vom letzten gezählten Versuch → Entfernung, zählt nicht
                 ├─ außerhalb Radius  → Entfernung (Stufen 3.1 App-Konzept), Versuch zählt
                 │                       → Versuche aufgebraucht? → Gesperrt
                 └─ im Radius         → „Erreicht“ (3,5 s), nächster Wegpunkt
                                          ├─ letzter → Servo auf, Geöffnet
                                          ├─ autoNext an  → sofort neuer Wegpunkt auswerten
                                          └─ autoNext aus → Aus
               Ergebnis bleibt stehen
                 ├─ Taster kurz → neue Messung (wie oben)
                 ├─ Taster lang (2 s) → Aus
                 └─ keine Bedienung → Auto-Aus
```

### 3.3 Bluetooth-Verbindung
Ist der Besitzer verbunden, zeigt das Display „Verbunden“. Die Box führt dann nur Befehle aus der App aus. Tastendrücke werden in dieser Zeit **nicht als Versuch gezählt**. Nach dem Trennen geht es mit dem Spielstand weiter.

### 3.4 Festlegungen
| Thema | Festlegung |
|---|---|
| Auto-Aus nach dem Ergebnis | **30 s** ohne Bedienung (Parameter, per App einstellbar) |
| GPS-Suchzeit | **3 min**, danach „Kein GPS“. Zählt nicht als Versuch |
| Verriegeln | Beim Übertragen eines Abenteuers fragt die App „Jetzt verriegeln?“, außerdem gibt es den App-Befehl „Spiel starten“. Ohne Handy: **BOOT kurz** in den Zuständen Leer oder Geöffnet, jeweils mit 10-s-Countdown (siehe unten). BOOT ist nur bei offener Box erreichbar |
| Rettungscode | **Auf der Box und per App.** Wirkung: Versuche zurücksetzen, Gesperrt → Bereit |

**Öffnen und Verriegeln durch den Besitzer per App** (jederzeit, auch mitten im Spiel), z. B. weil vergessen wurde, etwas in die Box zu legen:

| App-Befehl | Servo | Spielstand danach |
|---|---|---|
| **Öffnen** | auf | Spielstand bleibt unverändert gespeichert. Die Box merkt sich, dass sie „vom Besitzer geöffnet“ wurde |
| **Verriegeln und fortsetzen** | zu | wie vor dem Öffnen: gleicher Wegpunkt, gleiche Versuche, gleiche letzte Position |
| **Verriegeln und neu starten** | zu | Bereit, Wegpunkt 1, Versuche zurückgesetzt, Protokoll des Spiels geleert |

**Verriegeln mit Countdown:** Vor jedem Verriegeln, ob per BOOT oder per App, zählt die Box **10 s** herunter. Das Display zeigt „Box verriegelt in 10 s … 1 s“, damit Zeit bleibt, den Deckel zu schließen. Jede Sekunde gibt es einen kurzen Ton. Beim Verriegeln selbst kommt ein deutliches Signal (zwei Töne), danach fährt der Servo auf „zu“. Ein Druck auf den Haupttaster während des Countdowns bricht ab („Verriegeln abgebrochen“). Die App zeigt den Countdown ebenfalls an.

Solange die Box „vom Besitzer geöffnet“ ist, zählt sie keine Versuche und zeigt beim Einschalten „Vom Besitzer geöffnet“. Ohne Handy verriegelt BOOT kurz und setzt das Spiel fort.

**Rettungscode an der Box** (nur im Zustand Gesperrt): Ziffern werden durch die **Anzahl kurzer Drücke** eingegeben, „0“ entspricht 10 Drücken. Jeder Druck gibt einen Klick-Ton, nach **1,5 s Pause** gilt die Ziffer als fertig und erscheint auf dem Display. Ein **langer Druck** schließt die Eingabe ab. Ist der Code falsch, erscheint „Falscher Code“ und der Zustand bleibt Gesperrt. Per App setzt der Besitzer die Versuche direkt zurück.

### 3.5 Uhrzeit
Die Box hat keine gepufferte Uhr. Die Zeit für Zeitfenster kommt **aus dem GPS** (UTC). Beim Verbinden setzt die App die Uhrzeit zusätzlich, für das Protokoll und für Anzeigen vor dem ersten Fix.

## 4. Akku

### 4.1 Grundgedanke
Die Box bleibt bei leerem Akku **verriegelt** (fail-closed, festgelegt 28.11.2026). Sonst könnte ein Spieler sie durch Leerlaufen öffnen. Ausgesperrt ist trotzdem niemand: **Über die von außen zugängliche USB-C-Buchse läuft die Box auch mit leerem Akku** (Lastaufteilung Q3/D3). Mit einem Ladegerät oder einer Powerbank geht das Spiel weiter, und der Besitzer kann per App öffnen. Die Notöffnung bleibt der letzte Ausweg.

### 4.2 Schwellen
Gemessen wird VSYS in Ruhe, also nicht während der Servo läuft: Mittelwert über mehrere Messungen, mit 50 mV Hysterese.

| VSYS (Akku) | Verhalten |
|---|---|
| ≥ 3,60 V | normal |
| < 3,60 V | Hinweis „Akku schwach“ beim Start, Status in der App |
| < 3,50 V | **Verriegeln wird verweigert** („Erst laden“). Spielen und Öffnen gehen weiter |
| < 3,40 V | „Akku leer – bitte über USB laden“, danach Aus. Ausnahme: Ergibt die laufende Auswertung „letzter Wegpunkt erreicht“, wird **zuerst geöffnet** |

### 4.3 Servo
- **Öffnen wird nie wegen Unterspannung abgebrochen.** Fällt die Spannung zu stark, versucht die Box es einmal erneut.
- **Verriegeln** bricht unter 3,2 V ab (wie in der Test-App), meldet den Fehler und lässt die Box offen.

### 4.4 Am USB
- Auf Rev 1 misst VSYS am USB ca. 4,7 V, also VBUS, nicht den Akku. **Akkustand und Ladezustand sind am USB nicht messbar.** Die STAT-Ausgänge des TP4056 gehen nur an die LEDs. Die Box zeigt am USB deshalb nur „USB“.
- Für Rev 2 vorgemerkt: eigener ADC-Kanal für VBAT, und CHRG/STDBY des TP4056 auf GPIOs.

## 5. Sprachen, Texte, Schrift

### 5.1 Welche Texte in welcher Sprache
| Textart | Beispiele | Herkunft | Sprache |
|---|---|---|---|
| **Abenteuertexte** | Startnachricht, „erreicht“, eigene Zu-früh/Zu-spät-Texte | im Abenteuer | wie vom Planer geschrieben |
| **Spieltexte** | „Suche Satelliten …“, „Noch 347 m“, „Zu spät!“, „Versuche: 3“ | **in der Firmware**, alle 5 Sprachen | Sprache des Abenteuers |
| **Systemtexte** | „Kein Abenteuer“, „Bluetooth an“, „Akku schwach“, „Box verriegelt in 10 s“, „Falscher Code“, Reset-Abfragen | **in der Firmware**, alle 5 Sprachen | **Box-Sprache** (Parameter, beim ersten Koppeln von der Handysprache übernommen) |

Warum in der Firmware und nicht mit dem Abenteuer übertragen: Systemtexte werden auch ohne Abenteuer gebraucht. Die Texte sind klein (rund 50 Einträge × 5 Sprachen, wenige KB), und neue Texte kommen ohnehin mit einem Firmware-Update.

**Eine Quelle für App und Firmware:** Die gemeinsame Tabelle ist `firmware/yarc_box/texts/box_texts.tsv` (Schlüssel, Art, de, en, fr, it, es; Art `game` oder `system`). `tools/gen_texts.py` erzeugt daraus `main/core/box_texts.hpp` für die Firmware und mit `--dart` die Datei `box_texts.dart` für die App (nur Spieltexte, dazu `boxCharset`). Platzhalter `{0}`, `{1}` bleiben, höchstens 16 Zeichen pro Zeile.

### 5.2 Schrift
- **Groß, 8 × 16 Pixel:** 4 Zeilen à 16 Zeichen, für Abenteuer- und Spieltexte (passt zu `fitsDisplay` in der App)
- **Klein, 5 × 8 Pixel:** 8 Zeilen à 25 Zeichen, für Service, Status und Test (festgelegt 29.11.2026, statt 6 × 8: geschlossener und 4 Zeichen mehr)
- **Zeichenvorrat:** ASCII plus alles für DE/EN/FR/IT/ES: ÄÖÜäöüß, ÀÂÇÉÈÊËÎÏÔÙÛàâçéèêëîïôùûÿŒœ, ÁÍÑÓÚáíñóú¡¿, ìò, dazu °, €, ·
- **Quelle (festgelegt 29.11.2026):** groß **Spleen 8×16** (BSD-2-Clause), klein **X11 misc-fixed 5×8** (gemeinfrei; 5×7 hat bei Großbuchstaben keine Akzente). Quellen in `firmware/yarc_box/fonts/`, umgewandelt mit `tools/gen_fonts.py`. Probebild: [schrift_probe.png](schrift_probe.png)
- **Zeichenvorrat der Box:** ASCII, Latin-1 (U+00A0–U+00FF), Œ œ € – 194 Zeichen je Schrift
- **Dieselbe Schrift in der App:** Die App bekommt dieselbe Zeichenliste. Der Editor meldet Zeichen, die die Box nicht kann, und die Vorschau verwendet dieselben Pixel. Unbekannte Zeichen zeigt die Box als „?“.
- **Folgearbeit in der App** (nach der Wahl der Schrift): Vorschau mit derselben Pixelschrift statt Menlo, Zeichenprüfung im Editor, `box_texts.dart` aus der gemeinsamen Tabelle erzeugen.

## 6. Standardwerte

Alle Werte mit „Parameter“ kann der Besitzer per App ändern.

### 6.1 Abenteuer
- **Ein aktives Abenteuer** auf der Box. Die Bibliothek bleibt in der App. Eine Übertragung ersetzt das alte Abenteuer und setzt den Spielstand zurück.
- Größe höchstens **32 KB** (CBOR). 10 Wegpunkte mit Texten liegen bei etwa 2–3 KB.

### 6.2 GPS
- **Gültige Position:** 3D-Fix, **≥ 5 Satelliten**, **HDOP ≤ 2,5** (beides Parameter). Wird das nicht erreicht, erscheint „GPS zu ungenau / Bitte ins Freie“, und es zählt nicht als Versuch.
- **Mittelung:** Sobald die Qualität reicht, werden 5 Positionen über 5 s gemittelt.
- **Entfernung:** Großkreis (Haversine). Radius je Wegpunkt laut Abenteuer, Standard 50 m.
- **NEO-6M:** 1 Hz, Bewegungsmodell „Fußgänger“, nur die nötigen NMEA-Sätze (GGA, RMC, GSA; GSV nur im Service).
- **Hinweis:** Ohne Pufferung über V_BCKP startet das GPS bei jedem Einschalten kalt (30 s bis mehrere Minuten). Ein Modul mit V_BCKP-Anschluss nutzt die Pufferung der Platine (U7): Ein Warmstart dauert dann nur Sekunden, wenn die Box in den letzten Stunden an war.

### 6.3 Servo
- **Endlagen frei einstellbar** für jedes Schloss und Box-Design. Gespeichert als Pulsbreite: Standard zu **1000 µs**, auf **2000 µs**, erlaubt 500–2500 µs.
- **Einstellen per App:** Schieberegler, der Servo folgt **live**. Die 5 V bleiben dabei an, das Display zeigt „Servo einstellen“. Buttons „Als ZU speichern“ und „Als AUF speichern“, dazu „Testen“ (fährt zu → auf → zu im normalen Ablauf). Beenden schaltet die 5 V ab.
- Optional „Richtung umkehren“, falls zu und auf vertauscht montiert sind. Das ergibt sich aber schon aus den beiden gespeicherten Werten.
- Bewegung **gleichmäßig über 0,6 s**, danach 5 V aus. Beim Einschalten fährt der Servo **nicht**, er bewegt sich nur bei Öffnen oder Verriegeln.
- Öffnen: bei Unterspannung **einmal wiederholen**, nie abbrechen (4.3).

### 6.4 LED-Ring (Parameter: an/aus)
| Zustand | LED |
|---|---|
| GPS-Suche | atmet (2 s Periode) |
| Ergebnis angezeigt | an |
| Bluetooth an, wartet | blinkt schnell (2 Hz) |
| Bluetooth verbunden | blinkt langsam (0,5 Hz) |
| Verriegel-Countdown | blinkt im Sekundentakt |
| Fehler, Gesperrt | Doppelblitz |
| sonst | aus |

### 6.5 Töne (Piezo, Parameter: Lautstärke aus/leise/laut)
Wie in der App (App-Konzept 5.2):
| Ereignis | Ton |
|---|---|
| Tastendruck | Klick |
| Entfernung „fern“ (≥ 500 m) | ein tiefer Ton |
| Entfernung „nah“ (< 500 m) | zwei aufsteigende Töne |
| Wegpunkt erreicht | kurze aufsteigende Melodie |
| Fehler (GPS, zu früh/spät, gesperrt) | absteigende Töne |
| Öffnen | Fanfare |
| Verriegeln | Countdown-Ticks, Doppelsignal (3.4) |

### 6.6 Protokoll
- Ringpuffer mit den **letzten 200 Einträgen**. So viele zeigt auch die Aktivierungskarte der App.
- Je Eintrag (ca. 32 Byte): UTC-Zeit, Position, Entfernung, Wegpunkt, Ergebnis (gezählt, nicht gezählt, erreicht, zu früh, zu spät, kein GPS, gesperrt), Satelliten, HDOP, Akkuspannung, Kennzeichen „Simulation“.
- Wird bei einem neuen Abenteuer und bei „Verriegeln und neu starten“ geleert.

### 6.7 Simulation
Zweck: ein Abenteuer am Schreibtisch durchspielen, ohne vor Ort zu sein. Nur bei Verbindung mit dem Besitzer.

**In der App:** Position wählen: Wegpunkt *n* plus Abstand in m (Schieberegler), Koordinaten oder Karte. Dazu ein Knopf **„Auslösen“**, der wie ein Tastendruck an der Box wirkt.

**Auf der Box:**
- Oben im Display steht dauerhaft **„SIMULATION“**, die LED blinkt wie bei einer Verbindung.
- Taster oder „Auslösen“ startet den normalen Ablauf. Die **GPS-Suche entfällt**, die Box verwendet die simulierte Position, mit derselben Auswertung, denselben Texten und Tönen wie im Spiel.
- **Zwei Modi:**
  - **Nur anzeigen** (Standard): Spielstand und Versuche bleiben unverändert. „Erreicht“ wird angezeigt, aber der Wegpunkt wechselt nicht. Am letzten Wegpunkt erscheint die Schlussnachricht **ohne** Servo.
  - **Mit Spielstand:** Wegpunkte werden wirklich weitergeschaltet, am Ende öffnet der Servo. So lässt sich der ganze Ablauf testen. Versuche zählen auch hier nicht.
- Protokolleinträge sind als Simulation markiert. Die Simulation endet beim Trennen der Verbindung. Danach empfiehlt die App „Verriegeln und neu starten“.

### 6.8 Sonstiges
- **Bluetooth-Name:** „YARC-“ plus vier Hexziffern aus der MAC-Adresse, z. B. „YARC-3F2A“. Der Besitzer kann einen eigenen Namen vergeben (Parameter, höchstens 12 Zeichen).
- **Display:** Helligkeit (Parameter), um 180° drehen (Parameter).

## 7. Speicher

### 7.1 Partitionen (16 MB Flash)
| Name | Typ | Größe | Inhalt |
|---|---|---|---|
| nvs | NVS | 64 KB | Parameter, Spielstand, Besitzer, BLE-Kopplungsschlüssel (NimBLE) |
| otadata | OTA-Daten | 8 KB | welche Firmware startet |
| phy_init | PHY | 4 KB | Funk-Kalibrierung |
| ota_0 | App | 3 MB | Firmware A |
| ota_1 | App | 3 MB | Firmware B (Update) |
| storage | LittleFS | 2 MB | Abenteuer, Protokoll |
| coredump | Coredump | 64 KB | Absturzdaten, per App auslesbar |
| frei | – | ~7,8 MB | Reserve (z. B. Bilder fürs Display, weitere Sprachen) |

Die Firmware mit NimBLE wird etwa 1,2–1,5 MB groß, 3 MB je Slot lassen also genug Luft.

### 7.2 Was wo liegt
| Daten | Ort | Schreiben |
|---|---|---|
| Parameter | NVS | bei Änderung per App |
| **Spielstand** (Zustand, Wegpunkt, Versuche, letzte gezählte Position, „vom Besitzer geöffnet“) | NVS | nach jedem gezählten Versuch bzw. Ereignis. Ein NVS-Commit ist atomar, auch bei plötzlichem Stromausfall |
| Abenteuer | LittleFS `/adv/current.cbor` | nur beim Übertragen: erst in eine temporäre Datei, CRC prüfen, dann umbenennen |
| Protokoll | LittleFS `/log/ring.bin`, feste Größe 200 × 32 Byte | pro Versuch ein Eintrag |

Flash-Abnutzung ist kein Thema: Selbst 50 Versuche am Tag sind für NVS und LittleFS mit ihrer Verteilung der Schreibzugriffe vernachlässigbar.

## 8. Firmware-Update

- **Über Bluetooth** durch den Besitzer: Die App überträgt das Image blockweise in den freien OTA-Slot (`esp_ota_write`). Am Ende werden SHA-256 und Größe geprüft, der Slot umgeschaltet und die Box neu gestartet. Dauer geschätzt 30–90 s.
- **Voraussetzung:** Akku ≥ 3,6 V oder USB. Die Abschaltautomatik ist während des Updates aus.
- **Rückfall (Rollback):** Die neue Firmware startet „auf Probe“. Erst wenn ein Selbsttest besteht (Display, GPS-UART, BLE gestartet), markiert sie sich als gültig. Sonst startet beim nächsten Reset wieder die alte Version (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`).
- **Neustart und Selbsthaltung:** Während des Neustarts ist IO15 kurz hochohmig. Der Bootloader-Hook setzt POWER_HOLD früh wieder. Dass das ohne JP3 sicher reicht, wird beim Umsetzen geprüft.
- **Herkunft der Firmware:** Die App bringt eine Version mit oder lädt die neueste aus den GitHub-Releases von YARC2 (sobald das Repo öffentlich ist).
- **USB** bleibt der Service-Weg (`idf.py flash`).

**Versionierung:** Firmware nach SemVer (`1.2.0`, in `PROJECT_VER`). Dazu getrennt die **Protokollversion** (BLE/CBOR) und die **Schema-Version** des Abenteuers. Die App liest alle drei über `Info` und lehnt Unpassendes mit klarer Meldung ab.

## 9. Reihenfolge der Umsetzung

| Schritt | Inhalt | Ergebnis |
|---|---|---|
| 1 | Projektgerüst `firmware/yarc_box` (C++), Treiber aus der Test-App übernehmen, Partitionstabelle | startet, Display, Taster, Abschaltautomatik laufen |
| 2 | Schrift (8×16, 6×8) und Texttabelle mit Generator | Texte in 5 Sprachen auf dem Display |
| 3 | **Spiellogik als reine C++-Bibliothek** ohne ESP-IDF, mit **Unit-Tests auf dem Mac** | Entfernungsstufen, Zeitfenster, Versuche, 50-m-Regel, autoNext, Rettungscode getestet |
| 4 | Ablauf auf der Box mit fest eingebautem Test-Abenteuer, Speicher (NVS, LittleFS), GPS-Mittelung, Servo, LED, Töne | spielbare Box ohne App |
| 5 | BLE: Kopplung und Besitzer, `Info`, `Config`, `Control`, `Log`; dann Abenteuer übertragen, Servo einstellen, Simulation | Box per App verwaltbar. **Protokoll wird hier mit der App festgelegt** |
| 6 | Firmware-Update über BLE mit Rollback | Updates ohne Kabel |
| 7 | Feinschliff: Display-Layouts, Stromsparen, Fehlerfälle, Reset-Funktionen | Version 1.0 |

Ab Schritt 5 kann die App-Seite parallel entstehen.

## 10. Offene Punkte
- GATT-Service im Detail: Charakteristiken, Befehle, CBOR-Nachrichten (Skizze im App-Konzept 7.4), in Schritt 5 mit der App
- Display: Layout der Bildschirme, Einheiten, Zeit- und Datumsformat (in Schritt 2/4 als Bilder zum Abstimmen)
