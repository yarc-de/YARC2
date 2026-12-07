# YARC 2.0 – Bluetooth-Protokoll Box ↔ App

Stand: 30.11.2026 – **abgestimmt**, Teile 5a–5c auf der Platine geprüft. Grundlagen: [Firmware-Konzept](Firmware-Konzept.md) Abschnitt 2, App-Konzept 7.4, [Architektur](Architektur.md) 3.3–3.6.

Protokollversion **1**. Die Box meldet sie in `info`. Passt sie nicht, zeigt die App „Bitte Firmware bzw. App aktualisieren“.

## 1. Verbindung und Sicherheit

| Thema | Festlegung |
|---|---|
| Stack | NimBLE (ESP-IDF), BLE 5 mit 1M-PHY, MTU bis 512 (die App fragt 247 an) |
| Einschalten | Haupttaster beim Einschalten **≥ 3 s halten** → Bluetooth an, LED blinkt schnell, Display „Bluetooth an“. Ohne Verbindung nach **60 s** wieder aus |
| Name | „YARC-“ + 4 Hex-Ziffern aus der MAC (z. B. „YARC-3F2A“), später einstellbar (12 Zeichen) |
| Werbung | Service-UUID und Name, dazu im Herstellerfeld ein Bit „hat Besitzer“, damit die App neue Boxen erkennt |
| Koppeln | LE Secure Connections, Passkey: Die **Box zeigt die 6-stellige PIN**, das Handy fragt sie ab (macht das Betriebssystem). Bonding: Das Handy merkt sich die Box und umgekehrt |
| Besitzer | Ohne Besitzer: Koppeln immer möglich, das erste gekoppelte Handy wird Besitzer. Mit Besitzer: neue Kopplungen werden abgelehnt, ein fremdes Handy wird getrennt |
| Zugriff | Alle Charakteristiken nur verschlüsselt **und** authentifiziert (MITM). Ein Handy ohne Kopplung kann also nichts lesen oder schreiben |
| Freigeben | `release` löscht alle Kopplungen in der Box. Das Handy behält seine Kopplung und meldet danach „Peer removed pairing information“ (iOS/macOS). Die App sagt deshalb nach dem Freigeben: „Box in den Bluetooth-Einstellungen entfernen (Gerät ignorieren)“ Ab Firmware 0.5.3 löscht die Box beim Freigeben und beim Start ohne Besitzer auch die Adresszuordnungen (NVS `nimble_bond/rpa_rec_N`, `ble_store_clear()` erfasst sie nicht). Sonst ist der Speicher nach drei Handys voll, und NimBLE trennt das gerade koppelnde Handy |
| Während der Verbindung | Display „Verbunden“, LED blinkt langsam. Tastendrücke zählen nicht als Versuch, die Box führt nur App-Befehle aus. Auto-Aus ruht. Nach dem Trennen: Bluetooth aus, Spiel weiter |

## 2. GATT-Service

Ein eigener Service mit drei Charakteristiken. Statt je einer Charakteristik für Info, Config, Log … (Skizze im App-Konzept 7.4) arbeitet das Protokoll mit **Anfragen und Antworten**. So kommen neue Funktionen ohne neue Charakteristiken dazu, und die App braucht nur einen Kanal.

| Charakteristik | UUID (Basis `5941xxxx-5243-4232-8f00-7961726332de`) | Richtung | Inhalt |
|---|---|---|---|
| Service | `59410000-…` | – | – |
| `request` | `59410001-…` | App → Box, Write (mit Antwort) | eine CBOR-Anfrage |
| `event` | `59410002-…` | Box → App, Notify | CBOR-Antworten und Meldungen |
| `bulk` | `59410003-…` | App → Box, Write ohne Antwort | Datenblöcke (Abenteuer, später Firmware) |

### 2.1 Anfrage und Antwort

Anfrage (CBOR-Map):

```
{ "id": 17, "cmd": "info" }
{ "id": 18, "cmd": "lock", "mode": "restart" }
```

Antwort (über `event`):

```
{ "id": 17, "ok": true, ...Daten }
{ "id": 18, "ok": false, "err": "lowBattery" }
```

- `id` zählt die App hoch (0–65535). Die Antwort trägt dieselbe `id`.
- Die Box arbeitet Anfragen der Reihe nach ab, höchstens eine gleichzeitig. Kommt eine neue, bevor die alte beantwortet ist, antwortet sie mit `err: "busy"`.
- Länger dauernde Befehle (Verriegeln mit Countdown) antworten sofort mit `ok` und melden den Fortschritt als Ereignis.
- Ist eine Antwort größer als ein Notify (MTU − 3), wird sie geteilt: `{"id":…, "part":0, "parts":3, "data":h'…'}`. Die App setzt `data` zusammen und dekodiert dann.

Fehlercodes: `busy`, `unknownCmd`, `badArgs`, `lowBattery`, `aborted`, `notAllowed`, `noAdventure`, `crc`, `tooLarge`, `storage`.

### 2.2 Ereignisse (ohne Anfrage, über `event`)

```
{ "ev": "status", ... }                          Spielstand, Akku, Schloss (bei jeder Änderung, sonst alle 5 s)
{ "ev": "countdown", "left": 7 }                 Verriegel-Countdown
{ "ev": "locked" } / { "ev": "lockCancelled" }   Countdown fertig bzw. am Taster abgebrochen
{ "ev": "gps", "sats": 6, "hdop": 1.4, ... }      nur während gpsTest
{ "ev": "result", "outcome": "distance", ... }   Auswertung in der Simulation
```

## 3. Befehle

| `cmd` | Argumente | Antwort / Wirkung |
|---|---|---|
| `info` | – | `proto`, `fw` (Version), `schema` (Abenteuer-Schema), `name`, `mac`, `battery` (`usb`/`normal`/`low`/`noLock`/`empty`), `vsysMv`, `lock` (`open`/`locked`/`unknown`), `game` (siehe `status`), `adventure` (`id`, `title`, `waypoints`) oder `null`, `logCount` |
| `status` | – | `phase` (`empty`/`ready`/`locked`/`finished`), `waypoint`, `attemptsWaypoint`, `attemptsTotal`, `attemptsLeft`, `ownerOpened`, `simulation` |
| `setTime` | `utc` (Sekunden) | stellt die Uhr der Box (für Protokoll und Anzeigen vor dem ersten Fix). Die App sendet das nach jedem Verbinden |
| `getConfig` | – | alle Parameter (Tabelle 4) |
| `setConfig` | `values`: Map mit beliebiger Teilmenge der Parameter | prüft Wertebereiche (alles oder nichts, Fehler `badArgs` mit `detail` = Schlüssel), speichert, wendet sofort an. Antwort = alle Parameter |
| `open` | – | Servo auf, „vom Besitzer geöffnet“ (Firmware-Konzept 3.4) |
| `lock` | `mode`: `continue`/`restart` | Countdown 10 s, dann zu. `continue`: gleicher Spielstand. `restart`: Wegpunkt 1, Versuche 0, Protokoll leer. Fehler `lowBattery` unter 3,5 V |
| `cancelLock` | – | Countdown abbrechen |
| `resetAttempts` | – | Versuche zurücksetzen (Gesperrt → Bereit) |
| `adventureBegin` | `size`, `crc32` | Übertragung beginnen (höchstens 32 KB). Danach Blöcke über `bulk` |
| `adventureCommit` | – | Länge und CRC prüfen, Abenteuer prüfen und übernehmen, Spielstand auf Anfang, Protokoll leer. Antwort: `adventureId`, `title`, `waypoints`. Fehler `incomplete`, `crc`, `badArgs` (mit `detail`, z. B. `waypoints[1].radius`), `tooLarge`, `storage`, `notAllowed` (ohne `adventureBegin`) |
| `adventureRead` | – | `adventure`: das gespeicherte Abenteuer als CBOR-Map (Schlüssel wie beim Senden), geteilt. Fehler `noAdventure` |
| `logRead` | `from`, `count` (≤ 50) | `total`, `from`, `count`, `entries`: Byte-String mit je 32 Byte (Format `LogEntry`, little-endian), geteilt. Index 0 = ältester Eintrag |
| `logClear` | – | Protokoll leeren |
| `gpsTest` | `on` | GPS-Ereignisse jede Sekunde senden, Satellitensuche wie bei einer Messung |
| `servoMove` | `us` | Servo live auf die Pulsbreite fahren (500–2500), 5 V bleibt an. Display „Servo einstellen“, solange nicht beschrieben (Rev 1). Ohne Befehl 60 s → automatisch `servoEnd` |
| `servoSave` | `which`: `closed`/`open`, `us` | Endlage speichern |
| `servoTest` | – | zu → auf → zu im normalen Ablauf, danach zurück in die gespeicherte Lage. Ereignis `servoTestDone` |
| `servoEnd` | – | Einstellen beenden, 5 V aus |
| `simulate` | `lat`, `lon`, `mode`: `show`/`play`, optional `utc` (Sekunden) | Simulation an (Firmware-Konzept 6.7), GPS-Suche entfällt. Erneut senden ändert die Position. `utc` (ab 0.5.4): Zeit nur für die Simulation, um Zeitfenster zu testen; die Uhr der Box bleibt. Fehlt sie, gilt die Uhr der Box. Display: „SIMULATION“ oben. Fehler `noAdventure` |
| `trigger` | – | wie ein Tastendruck in der Simulation (der Haupttaster wirkt genauso). Ergebnis als Ereignis `result`: `outcome`, `waypoint`, `distanceM`, `counted`, `attemptsLeft`, `openBox`, `lines` (Display-Zeilen). `play` öffnet am Ende das Schloss |
| `simulateEnd` | – | Simulation aus |
| `test` | `what`: `display`/`buzzer`/`led` | kurzer Test der Teile |
| `release` | – | „Box freigeben“: Besitzer und alle Kopplungen löschen, danach trennen |
| `reboot` | – | Neustart |

Firmware-Update (`otaBegin`, `otaCommit`) folgt in Schritt 6 mit demselben `bulk`-Kanal.

## 4. Parameter (`getConfig` / `setConfig`)

| Schlüssel | Typ, Bereich | Standard |
|---|---|---|
| `servoClosedUs`, `servoOpenUs` | 500–2500 | 1000, 2000 |
| `minSatellites` | 3–12 | 5 |
| `maxHdop` | 1,0–10,0 | 2,5 |
| `autoOffS` | 10–600 | 30 |
| `volume` | `off`/`quiet`/`loud` | `loud` |
| `led` | bool | true |
| `brightness` | 0–255 | 128 |
| `rotated` | bool | false |
| `language` | `de`/`en`/`fr`/`it`/`es` | `de` (die App setzt beim ersten Koppeln die Handy-Sprache) |
| `bleName` | bis 12 Zeichen | „YARC-xxxx“ |
| `yards` | bool (imperial unter 0,6 mi in Yards) | false |
| `gpsSim` | bool: GPS simulieren statt Modul an J5 (Entwicklung, Box ohne GPS-Modul), gilt sofort und nach dem Neustart (ab 0.5.5) | false |

## 5. Abenteuer übertragen

Format: **CBOR mit denselben Schlüsseln wie das JSON der App** (`Adventure.toJson()` in `model.dart`), ohne die Teile, die nur die App kennt (`hint`, `found`, `finale`, `skin`, Medien). Die App wandelt ihre Map einfach nach CBOR. Zeitpunkte bleiben ISO-8601-Texte mit Offset (`"2026-12-24T16:00:00+01:00"`), daraus liest die Box auch den Offset für die Anzeige.

Ablauf:
1. `adventureBegin {size, crc32}`
2. Blöcke über `bulk`: 4 Byte Offset (little-endian) + Daten, bis MTU − 3 Byte je Block
3. `adventureCommit` → Box prüft CRC, dekodiert, prüft die Regeln (1–10 Wegpunkte, Radius 10–2000 m, Texte passen in den Zeichenvorrat der Box …), schreibt `/adv/current.cbor` (erst temporär, dann umbenennen), setzt den Spielstand auf Anfang
4. Die App fragt „Jetzt verriegeln?“ → `lock {mode: "restart"}`

Die Box prüft selbst, verlässt sich aber nicht nur darauf: Die App prüft vorher dieselben Regeln (`validation.dart`, „box-tauglich“).

## 6. Testen ohne App

Ein Python-Werkzeug auf dem Mac (`tools/yarc_ble.py`, Bibliotheken `bleak` und `cbor2` in einer eigenen venv): `scan`, `pair`, `info`, `config`, `lock`, `open`, `adventure send <datei.json>`, `log` … So lässt sich die Firmware Schritt für Schritt prüfen, bevor die App ihre Seite baut. Das Koppeln mit PIN übernimmt macOS mit seinem eigenen Dialog.

## 7. Umsetzung in Teilschritten

| Teil | Inhalt | Prüfbar mit |
|---|---|---|
| 5a | NimBLE, Einschalten per Langdruck, Werbung, Koppeln mit PIN, Besitzer, fremde Handys abweisen, `info`, `status`, `setTime`, `open`, `lock`, `release` | `yarc_ble.py` |
| 5b | `getConfig`/`setConfig`, `logRead`, `gpsTest`, Servo einstellen, `test` | `yarc_ble.py` |
| 5c | CBOR-Decoder in core (Mac-Tests), Abenteuer übertragen und von LittleFS laden, Simulation per App | `yarc_ble.py`, dann App |
| 5d | App-Seite (Flutter, `flutter_blue_plus`): Box finden, koppeln, Status, Parameter, Abenteuer übertragen, Protokoll auf der Karte | iPhone/Android (BLE geht nicht im Simulator) |
