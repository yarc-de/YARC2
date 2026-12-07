# YARC 2.0 – Software-Architektur der Box-Firmware

Stand: 29.11.2026 – **freigegeben**, Umsetzung läuft (siehe Abschnitt 5). Code: `firmware/yarc_box`.
Grundlage: [Firmware-Konzept](Firmware-Konzept.md). Die Diagramme sind in Mermaid geschrieben (GitHub und VS Code zeigen sie direkt an).

## 1. Schichten

```
┌──────────────────────────────────────────────────────────────┐
│ app        BoxController (Ablauf/Zustände), Screens          │
├──────────────────────────────────────────────────────────────┤
│ services   LockController, PowerManager, Storage, ActivityLog│
│            BleService, CommandHandler, OtaUpdater, Simulator │
├──────────────────────────────────────────────────────────────┤
│ core       GameEngine, Adventure, GameState, GameTexts,      │
│ (rein C++, DistanceFormat, TimeFormat, GeoMath, TextCatalog, │
│ Mac-Tests) RescueCodeInput, AdventureCodec                   │
├──────────────────────────────────────────────────────────────┤
│ hal        Display, Servo, Buzzer, LedRing, MainButton,      │
│            BootButton, Gps, PowerHw                          │
├──────────────────────────────────────────────────────────────┤
│ drivers    C-Treiber aus der Test-App (sh1106, Font, NMEA)   │
│            ESP-IDF, NimBLE, LittleFS, NVS                    │
└──────────────────────────────────────────────────────────────┘
```

Regeln:
- **core** kennt kein ESP-IDF. Damit läuft die Spiellogik in Unit-Tests auf dem Mac.
- Höhere Schichten nutzen nur tiefere, nie umgekehrt. Meldungen nach oben laufen über **Events**.
- **Ein Ablauf-Task** (BoxController) entscheidet alles. GPS-Empfang und BLE laufen in eigenen Tasks und schicken Events in seine Queue. Damit gibt es keine konkurrierenden Zugriffe auf Display, Servo oder Spielstand.

## 2. Klassendiagramm

### 2.1 Überblick (Beziehungen)

```mermaid
classDiagram
    direction TB
    class BoxController
    class Screens
    class EventQueue
    class GameEngine
    class Adventure
    class GameState
    class LockController
    class PowerManager
    class Storage
    class ActivityLog
    class BleService
    class CommandHandler
    class OtaUpdater
    class Simulator
    class Display
    class Servo
    class Buzzer
    class LedRing
    class MainButton
    class BootButton
    class Gps
    class PowerHw

    BoxController --> EventQueue : liest
    BoxController --> Screens
    BoxController --> GameEngine
    BoxController --> LockController
    BoxController --> PowerManager
    BoxController --> Storage
    BoxController --> ActivityLog
    BoxController --> BleService
    BoxController --> Simulator
    BoxController --> Buzzer
    BoxController --> LedRing
    BoxController --> Gps
    GameEngine --> Adventure
    GameEngine --> GameState
    Screens --> Display
    LockController --> Servo
    LockController --> PowerHw
    PowerManager --> PowerHw
    BleService --> CommandHandler
    CommandHandler --> EventQueue : schreibt
    CommandHandler --> OtaUpdater
    MainButton --> EventQueue : schreibt
    BootButton --> EventQueue : schreibt
    Gps --> EventQueue : schreibt
    Storage --> Adventure : lädt/speichert
    Storage --> GameState : lädt/speichert
```

### 2.2 core – Spiellogik (ohne Hardware, testbar auf dem Mac)

Feinentwurf mit Schritt 3 (29.11.2026). Die Regeln sind dieselben wie in der App (`game.dart`, `distance.dart`), damit App-Vorschau und Box gleich entscheiden. Feste Größen statt dynamischer Container: Ein Abenteuer hat höchstens 10 Wegpunkte, Texte haben feste Puffer (`FixedString`).

```mermaid
classDiagram
    direction LR
    class Adventure {
        +FixedString title
        +Settings settings
        +array~Waypoint,10~ waypoints
        +uint8 count
        +waypointCount() int
        +isLast(index) bool
    }
    class Settings {
        +Lang language
        +Units units
        +optional~TimeFmt~ timeFmt
        +optional~DateFmt~ dateFmt
        +uint16 maxAttemptsTotal (0 = unbegrenzt)
        +FixedString rescueCode
        +bool autoNext
        +time() TimeFmt
        +date() DateFmt
    }
    class Waypoint {
        +FixedString title
        +GeoPoint target
        +float radiusM
        +uint16 maxAttempts (0 = unbegrenzt)
        +optional~TimeWindow~ window
        +Messages messages
    }
    class TimeWindow {
        +UtcTime from
        +UtcTime to
        +int16 offsetMin
    }
    class GameState {
        +uint8 waypoint
        +uint16 attemptsWaypoint
        +uint16 attemptsTotal
        +bool hasLast
        +GeoPoint lastCounted
        +bool finished
        +bool ownerOpened
        +bool started
    }
    class GameEngine {
        +GameEngine(Adventure)
        +state() GameState
        +setState(GameState)
        +phase() Phase
        +attemptsLeft() int
        +evaluate(GeoPoint pos, UtcTime now, EvalMode) EvalResult
        +applyRescueCode(string_view code) bool
        +resetAttempts()
        +restart()
        +setOwnerOpened(bool)
        +markStarted()
    }
    class EvalResult {
        +Outcome outcome
        +float distanceM
        +bool counted
        +bool stateChanged
        +int attemptsLeft
        +WindowHint window
        +bool openBox
        +bool continueNext
    }
    class GameTexts {
        +idle(GameEngine)$ DisplayLines
        +result(GameEngine, EvalResult, UtcTime now)$ DisplayLines
        +wrap(text, width)$ DisplayLines
    }
    class DistanceFormat {
        +format(float meters, Units, Lang, bool yards)$ DistanceText
        +formatNumber(double, decimals, Lang)$ string
        +isNear(float meters)$ bool
    }
    class TimeFormat {
        +formatWhen(UtcTime t, int16 offsetMin, UtcTime now, Settings)$ string
    }
    class GeoMath {
        +distanceM(GeoPoint a, GeoPoint b)$ double
        +average(GeoPoint* p, int n)$ GeoPoint
    }
    class TextCatalog {
        +get(TextId, Lang, args)$ string
        +raw(TextId, Lang)$ string
        +nextLang(Lang)$ Lang
    }
    class RescueCodeInput {
        +onPress(uint32 nowMs)
        +onTick(uint32 nowMs) bool
        +onLongPress() string
        +digits() string
        +reset()
    }
    class AdventureCodec {
        +decode(bytes)$ expected~Adventure~
        +encode(Adventure)$ bytes
    }

    Adventure *-- Settings
    Adventure *-- "1..10" Waypoint
    Waypoint *-- "0..1" TimeWindow
    GameEngine --> Adventure
    GameEngine *-- GameState
    GameEngine ..> EvalResult : liefert
    GameEngine ..> GeoMath
    GameTexts ..> GameEngine
    GameTexts ..> DistanceFormat
    GameTexts ..> TimeFormat
    GameTexts ..> TextCatalog
    AdventureCodec ..> Adventure
```

| Aufzählung | Werte |
|---|---|
| `Phase` | `Empty` (kein Abenteuer) · `Ready` · `Locked` (Versuche aufgebraucht, abgeleitet) · `Finished` (letzter Wegpunkt erreicht) |
| `EvalMode` | `Play` (Tastendruck im Spiel) · `Free` (zählt nie als Versuch, Spielstand läuft weiter: autoNext-Messung, Simulation „mit Spielstand“) · `Preview` (ändert nichts: Simulation „nur anzeigen“, „vom Besitzer geöffnet“) |
| `Outcome` | `NoAdventure` · `AlreadyFinished` · `Locked` · `TooLate` · `TooEarly` · `Distance` · `Reached` · `Finished` |
| `WindowHint` | `None` · `From` (Zeile „ab …“) · `Until` (Zeile „bis …“) |

Regeln von `evaluate` in dieser Reihenfolge (wie `Game.press` der App):
1. Kein Abenteuer → `NoAdventure`. Schon geöffnet → `AlreadyFinished`. Keine Versuche übrig → `Locked`.
2. Zeitfenster vorbei → `TooLate`, zählt nicht.
3. Zu früh **und** im Radius → `TooEarly`, zählt nicht. Zu früh außerhalb des Radius zählt normal, mit Zeile „ab …“.
4. Versuch zählt, außer bei ≤ 50 m Abstand zum letzten gezählten Versuch am selben Wegpunkt oder bei `Free`/`Preview`.
5. Im Radius → `Reached` (nächster Wegpunkt, Versuche des Wegpunkts und letzte Position zurückgesetzt) bzw. `Finished` beim letzten Wegpunkt (`openBox`).
6. Sonst `Distance` mit Entfernung, Zeitfenster-Zeile und verbleibenden Versuchen. War es der letzte Versuch, ist die Phase danach `Locked`.

Ist „vom Besitzer geöffnet“ gesetzt, wertet die Engine wie `Preview` aus. GPS-Qualität (Satelliten, HDOP) und Mittelung prüft der BoxController vorher (Schritt 4). `AdventureCodec` folgt mit dem BLE-Protokoll in Schritt 5.

### 2.3 hal – Hardware

```mermaid
classDiagram
    direction LR
    class Display {
        +init() bool
        +restart() bool
        +clear()
        +text(x, y, string, Font)
        +textCentered(y, string, Font)
        +progressBar(x, y, w, h, permille)
        +flush() bool
        +setOn(bool)
        +setBrightness(uint8)
        +setRotated(bool)
        +textWidth(string, Font) int
        +separator(y)
        +present() bool
    }
    class Servo {
        +moveTo(uint16 pulseUs, uint16 durationMs) MoveResult
        +hold(uint16 pulseUs)
        +release()
        -enable5V(bool)
    }
    class Buzzer {
        +init()
        +play(Sound)
        +setVolume(Volume)
        +stop()
        +waitIdle(uint32 timeoutMs) bool
    }
    class LedRing {
        +setPattern(LedPattern)
        +update(uint32 nowMs)
    }
    class MainButton {
        +start(EventQueue)
        +isPressed() bool
        +heldSinceBoot() bool
        +heldMs() uint32
    }
    class BootButton {
        +start(EventQueue)
    }
    class Gps {
        +start(EventQueue)
        +configure()
        +latest() GpsFix
        +setVerbose(bool)
    }
    class GpsFix {
        +GeoPoint pos
        +UtcTime time
        +uint8 satellites
        +float hdop
        +bool fix3d
    }
    class PowerHw {
        +init()
        +hold(bool)
        +vsysMv() int
        +usbPresent() bool
        +deepSleepUntilButton()
        +resetReason() ResetReason
        +vbusMv() int
    }
    class EventQueue {
        +post(EventType) bool
        +wait(Event, timeoutMs) bool
    }
    class Debouncer {
        +update(bool pressed, uint32 nowMs) bool
        +pressed() bool
    }
    Gps ..> GpsFix
    MainButton --> Debouncer
    BootButton --> Debouncer
```

### 2.4 services und app

```mermaid
classDiagram
    direction LR
    class BoxController {
        +run()
        -handle(Event)
        -enter(BoxScreen)
        -startSession()
        -measure()
        -showResult(EvalResult)
        -onReached(EvalResult)
    }
    class Screens {
        +splash(version)
        +holdToPowerOff(uint32 heldMs)
        +poweringOff(ShutdownReason)
        +bootHold()
        +boot(Adventure)
        +message(Messages, Lang)
        +searching(GpsFix, int secondsLeft)
        +result(EvalResult, Lang)
        +lockCountdown(int seconds)
        +blePairing(uint32 pin)
        +bleStatus(BleState)
        +simulationBanner()
        +service(ServiceInfo)
    }
    class LockController {
        +open(OpenReason) bool
        +lockWithCountdown(LockMode) void
        +cancelCountdown()
        +calibrate(uint16 pulseUs)
        +saveClosed(uint16 pulseUs)
        +saveOpen(uint16 pulseUs)
        +isLocked() bool
    }
    class PowerManager {
        +begin(uint16 autoOffS)
        +shutdownReason() ShutdownReason
        +vsysMv() int
        +secondsUntilAutoOff() int
        +activity()
        +tick(uint32 nowMs) PowerAction
        +batteryLevel() BatteryLevel
        +canLock() bool
        +shutdown(ShutdownReason)
        +setOtaActive(bool)
    }
    class Storage {
        +init() bool
        +loadParams() Params
        +saveParams(Params)
        +loadGameState() GameState
        +saveGameState(GameState)
        +loadAdventure() optional~Adventure~
        +beginAdventureWrite(size, crc)
        +writeAdventureChunk(offset, bytes)
        +commitAdventure() bool
        +factoryReset(ResetScope)
    }
    class ActivityLog {
        +append(LogEntry)
        +read(from, count) vector~LogEntry~
        +clear()
    }
    class BleService {
        +enable(uint32 timeoutMs)
        +disable()
        +isConnected() bool
        +state() BleState
        +notify(Channel, bytes)
        -onPasskeyDisplay(uint32 pin)
        -onAuthComplete(bool ok, bool isOwner)
    }
    class CommandHandler {
        +onControl(bytes cbor)
        +onConfigWrite(bytes cbor)
        +onAdventureChunk(bytes)
        +infoSnapshot() bytes
    }
    class OtaUpdater {
        +begin(size, sha256) bool
        +write(offset, bytes) bool
        +finish() bool
        +abort()
        +confirmIfPending()$
    }
    class Simulator {
        +set(GeoPoint pos, SimMode mode)
        +clear()
        +active() bool
        +position() GeoPoint
        +mode() SimMode
    }
    class Params {
        +uint16 servoClosedUs
        +uint16 servoOpenUs
        +uint8 minSatellites
        +float maxHdop
        +uint16 autoOffS
        +Volume volume
        +bool ledEnabled
        +uint8 brightness
        +bool rotated
        +Lang boxLanguage
        +string bleName
    }

    BoxController --> Screens
    BoxController --> LockController
    BoxController --> PowerManager
    BoxController --> Storage
    BoxController --> ActivityLog
    BoxController --> BleService
    BoxController --> Simulator
    BleService --> CommandHandler
    CommandHandler --> OtaUpdater
    Storage ..> Params
```

### 2.5 Events (Queue des BoxControllers)

| Event | Quelle | Inhalt |
|---|---|---|
| `ButtonPressStart`, `ButtonShort` (< 2 s), `ButtonLongHeld` (2 s erreicht, noch gedrückt), `ButtonLong` (nach ≥ 2 s losgelassen) | MainButton | – |
| `BootShort`, `BootHold10s` | BootButton | – |
| `GpsUpdate` | Gps (1 Hz) | – (BoxController liest `Gps::latest()`) |
| `ResetGame` | DebugConsole | – (nur Entwicklung) |
| `BleConnected`, `BleDisconnected`, `BlePasskey` | BleService | PIN |
| `Command` | CommandHandler | Befehl + Parameter (Öffnen, Verriegeln, Simulation, Auslösen, Servo kalibrieren, Test …) |
| `AdventureReceived` | CommandHandler | – |
| `Tick` | Timer (100 ms) | Zeit für Auto-Aus, Countdown, LED |

Jedes Event trägt den Zeitstempel in ms. Die `EventQueue` liegt in **hal**, weil dort die ersten Erzeuger sitzen (Taster). Warum zwei Events für „lang“: Der Haupttaster schaltet die Versorgung direkt. Solange er gedrückt ist, bleibt die Box an. Ausgeschaltet wird deshalb erst beim Loslassen (`ButtonLong`), `ButtonLongHeld` gibt vorher Ton und Hinweis.

### 2.6 Schritt 4a: Messung, GPS-Simulation, Spielablauf

Feinentwurf 29.11.2026. Schritt 4 ist in drei Teile geteilt: **4a** GPS, Messung und Spielablauf mit Tönen und LED (Spielstand nur im RAM, GPS simuliert oder echt), **4b** Speicher (NVS, Protokoll), **4c** Servo, Verriegeln, Rettungscode an der Box. `GpsFix` wandert nach core, damit NMEA-Auswertung und Mittelung auf dem Mac testbar sind.

```mermaid
classDiagram
    direction LR
    class GpsFix {
        +bool valid
        +GeoPoint pos
        +bool hasTime
        +UtcTime time
        +uint8 satellites
        +float hdop
        +bool fix3d
    }
    class NmeaParser {
        +feed(char c) bool
        +fix() GpsFix
        +sentences() uint32
        +checksumErrors() uint32
    }
    class GpsMeasurement {
        +start(uint32 nowMs, uint32 timeoutMs, GpsQuality)
        +onFix(GpsFix, uint32 nowMs) State
        +onTick(uint32 nowMs) State
        +state() State
        +position() GeoPoint
        +time() UtcTime
        +samples() int
        +secondsLeft(uint32 nowMs) int
    }
    class Gps {
        +start(EventQueue)
        +latest() GpsFix
        +setSimulated(bool)
        +simulated() bool
        +simSetPosition(GeoPoint)
        +simSetQuality(SimQuality)
        +simSetTime(UtcTime)
        +simRestartAcquisition()
    }
    class LedRing {
        +init()
        +setPattern(LedPattern)
        +setEnabled(bool)
    }
    class SimScript {
        +next() SimStep
        +setEnabled(bool)
        +enabled() bool
        +reset()
        +index() int
    }
    class DebugConsole {
        +start()
    }
    class BoxController {
        -startMeasurement()
        -finishMeasurement()
        -showOutcome(EvalResult)
    }
    NmeaParser ..> GpsFix
    GpsMeasurement ..> GpsFix
    Gps *-- NmeaParser
    Gps ..> GpsFix
    BoxController --> Gps
    BoxController --> GpsMeasurement
    BoxController --> LedRing
    BoxController --> SimScript
    DebugConsole --> Gps
    DebugConsole --> SimScript
    DebugConsole --> EventQueue : press, reset
```

| Klasse | Schicht | Aufgabe |
|---|---|---|
| `NmeaParser` | core | NMEA-Sätze zeichenweise zusammensetzen, Prüfsumme, GGA/RMC/GSA auswerten. Ein fertiger GGA-Satz ergibt einen neuen `GpsFix` (1 Hz) |
| `GpsMeasurement` | core | Eine Messung nach Tastendruck: warten, bis die Qualität reicht (3D-Fix, ≥ 5 Satelliten, HDOP ≤ 2,5, Uhrzeit), dann 5 Positionen mitteln. `State` = `Searching` · `Averaging` · `Done` · `NoFix` (nie ein Fix bis zur Zeitgrenze) · `BadFix` (Fix, aber zu ungenau). Zeitgrenze 3 min, in der Simulation 30 s |
| `Gps` | hal | UART1 mit 9600 Baud, eigener Task, meldet `GpsUpdate` jede Sekunde. **Simulation:** Statt der UART-Daten erzeugt derselbe Task Fixes aus einer gesetzten Position, Uhrzeit und Qualität. Nach `simRestartAcquisition()` dauert die „Satellitensuche“ 3 s |
| `LedRing` | hal | LED des Haupttasters (IO21, LEDC Timer 2/Kanal 2), eigener 20-ms-Timer. Muster nach Firmware-Konzept 6.4: `Off`, `On`, `Breathe`, `BlinkFast`, `BlinkSlow`, `BlinkSecond`, `DoubleFlash` |
| `SimScript` | app | Ablauf für das Test-Abenteuer: je Messung die nächste Position (Wegpunkt + Abstand nach Norden) und optional eine Uhrzeit |
| `DebugConsole` | app | Befehle über USB (`idf.py monitor`): Position, Uhrzeit, GPS-Qualität setzen, Taster drücken, Spiel neu starten. Nur für die Entwicklung |
| `TestAdventure` | app | Fest eingebautes Test-Abenteuer, bis Abenteuer per App kommen (Schritt 5) |

Neue Events: `GpsUpdate` (Gps, 1 Hz), `ResetGame` (DebugConsole). Ablauf im BoxController:

```mermaid
stateDiagram-v2
    [*] --> Splash
    Splash --> Title : erstes Einschalten (1,5 s)
    Splash --> Idle : Bereit
    Splash --> Static : Gesperrt / Geöffnet
    Title --> Idle : 3 s
    Idle --> Searching : 3 s oder Taster kurz
    Searching --> Result : Messung fertig → evaluate(Play)
    Searching --> Result : NoFix / BadFix (zählt nicht)
    Result --> Searching : Taster kurz (Phase Bereit)
    Result --> Reached : Outcome Reached
    Reached --> NextIdle : autoNext (3,5 s)
    Reached --> [*] : ohne autoNext → Aus
    NextIdle --> Result : 3 s, evaluate(Free) mit derselben Position
    Static --> Static : Taster kurz → Text erneut
    Result --> [*] : Taster lang / Auto-Aus
```

BOOT kurz zeigt bis 4c den Service-Status (BOOT kurz erneut: zurück). Während `Searching` und der zeitgesteuerten Bildschirme zählt das Auto-Aus nicht.

### 2.7 Schritt 4b: Speicher

Feinentwurf 29.11.2026, nach Firmware-Konzept 7.2.

```mermaid
classDiagram
    direction LR
    class Storage {
        +init() bool
        +loadParams(Params) bool
        +saveParams(Params) bool
        +loadGameState(uint32 adventureId, GameState) bool
        +saveGameState(uint32 adventureId, GameState) bool
        +eraseGameState()
    }
    class ActivityLog {
        +init() bool
        +append(LogEntry) bool
        +count() int
        +read(int index, LogEntry) bool
        +clear() bool
    }
    class LogEntry {
        +uint32 utc
        +int32 lat1e7
        +int32 lon1e7
        +uint32 distanceM
        +uint8 waypoint
        +LogResult result
        +uint8 satellites
        +uint8 hdop10
        +uint16 vsysMv
        +uint8 flags
        +make(...)$ LogEntry
    }
    class LogRing {
        +kCapacity = 200
        +push() int slot
        +slotOf(int index) int
        +count() int
    }
    class AdventureId {
        +of(Adventure)$ uint32
    }
    Storage ..> Params
    Storage ..> GameState
    ActivityLog *-- LogRing
    ActivityLog ..> LogEntry
    BoxController --> Storage
    BoxController --> ActivityLog
```

| Klasse | Schicht | Aufgabe |
|---|---|---|
| `AdventureId` | core | CRC32 über alle spielrelevanten Felder des Abenteuers. Passt der gespeicherte Spielstand nicht zur Kennung (anderes Abenteuer), beginnt das Spiel von vorn |
| `LogEntry`, `LogRing` | core | Protokolleintrag mit genau 32 Byte und die Ringpuffer-Rechnung (200 Einträge, ältester wird überschrieben), auf dem Mac getestet |
| `Storage` | services | NVS-Namensraum `yarc`: Blob `params` und Blob `game` (Version, Abenteuer-Kennung, GameState). Jeder Blob beginnt mit einer Formatversion. Passt sie nicht, gelten die Standardwerte. Ein Commit im NVS ist atomar, auch bei Stromausfall |
| `ActivityLog` | services | LittleFS auf der Partition `storage` (Komponente `joltwallet/littlefs`), Datei `/data/log.bin`: Kopf (Version, Anfang, Anzahl) und 200 Plätze à 32 Byte. Je Auswertung ein Eintrag, dann der Kopf |

Wann gespeichert wird (BoxController):
- **Spielstand:** nach jeder Auswertung mit `stateChanged`, nach `markStarted`, Neustart und Rettungscode. Nur wenn er sich wirklich geändert hat.
- **Protokoll:** jede Auswertung mit Position (gezählt, nicht gezählt, erreicht, geschafft, zu früh, zu spät, gesperrt) und jede gescheiterte Messung (kein GPS, zu ungenau). „Verriegeln und neu starten“ bzw. `reset` leert es.
- **Parameter:** beim ersten Start die Standardwerte, später bei Änderung per App (Schritt 5).

### 2.8 Schritt 4c: Servo, Verriegeln, Rettungscode

Feinentwurf 29.11.2026, nach Firmware-Konzept 3.4, 4.2, 4.3 und 6.3. Der Countdown ist Teil des Ablaufs (BoxController, Tick), der LockController bewegt nur das Schloss und prüft den Akku.

```mermaid
classDiagram
    direction LR
    class Servo {
        +init()
        +moveTo(uint16 fromUs, uint16 toUs, bool abortOnLowVoltage) MoveResult
        +off()
    }
    class MoveResult {
        +bool aborted
        +int vsysBeforeMv
        +int vsysMinMv
    }
    class LockController {
        +LockController(Servo, PowerManager, Storage, Params)
        +init()
        +open() bool
        +close() LockResult
        +isLocked() bool
        +known() bool
    }
    class BoxController {
        -startLockCountdown()
        -finishLock()
        -onRescuePress()
        -submitRescue()
    }
    Servo ..> MoveResult
    LockController --> Servo
    LockController --> PowerManager : canLock()
    LockController --> Storage : Schlossstatus
    BoxController --> LockController
    BoxController --> RescueCodeInput
```

| Teil | Verhalten |
|---|---|
| `Servo` (hal) | LEDC Timer 0/Kanal 0, 50 Hz. Je Bewegung: 5 V ein (IO13), 20 ms warten, Puls in 0,6 s gleichmäßig von `fromUs` nach `toUs`, dabei VSYS messen. Danach PWM aus, IO12 LOW, 5 V aus und **400 ms warten, bevor wieder jemand auf I²C darf** (Rev 1, Störung durch den Boost). Das nächste Bild sendet die Display-Einstellungen ohnehin neu |
| `LockController` (services) | `close()`: verweigert unter 3,5 V am Akku (`LowBattery`), bricht unter 3,2 V ab (`Aborted`, Box bleibt offen). `open()`: nie wegen Unterspannung abbrechen, bei Einbruch einmal wiederholen. Merkt sich „verriegelt“ im NVS (Schlüssel `lock`), damit die nächste Bewegung von der richtigen Endlage startet. Ist der Stand unbekannt (neue Platine), fährt der Servo die Endlage direkt an |
| **BOOT kurz** | startet immer den Verriegel-Countdown (10 s, Ton je Sekunde, LED im Sekundentakt). Haupttaster kurz bricht ab („Verriegeln abgebrochen“). Bei 0: zwei Töne, Servo zu. Danach: Spiel **geöffnet** (letzter Wegpunkt erreicht) → neu starten (Wegpunkt 1, Protokoll leer); sonst weiter wie vorher, „vom Besitzer geöffnet“ wird gelöscht. Anschließend „Box verriegelt“ und Aus, damit kein Versuch am Versteck zählt |
| **Letzter Wegpunkt** | Spielstand speichern, Schlussnachricht und Fanfare, dann `open()` |
| **Gesperrt** | Der Haupttaster gibt den Rettungscode ein (`RescueCodeInput`): kurze Drücke zählen die Ziffer, 1,5 s Pause schließt sie ab, langer Druck prüft. Ohne eingegebene Ziffer bleibt der lange Druck „Aus“. Richtig → Versuche zurück, Messung. Falsch → „Falscher Code“, weiter gesperrt |
| **Vom Besitzer geöffnet** | Beim Einschalten „Vom Besitzer geöffnet“, keine Messung. Bis zur App (Schritt 5) setzt die Konsole das mit `open` |

Der Service-Status liegt ab 4c auf dem Konsolenbefehl `service` (BOOT kurz ist jetzt „verriegeln“). Neue Events: `LockRequest` (BOOT kurz, Konsole `lock`), `OwnerOpen` (Konsole `open`, später App), `ServiceToggle` (Konsole).

### 2.9 Schritt 5a: Bluetooth (Kopplung, Besitzer, erste Befehle)

Feinentwurf 29.11.2026, Protokoll: [BLE-Protokoll.md](BLE-Protokoll.md). Abgestimmt: Anfrage/Antwort über drei Charakteristiken, Test mit einem Python-Werkzeug auf dem Mac, App-Seite nach 5a–5c.

```mermaid
classDiagram
    direction LR
    class CborWriter {
        +map(n) / array(n)
        +key(text) / text / uint / sint / boolean / real / bytes / null
        +data() bytes
    }
    class CborReader {
        +CborReader(bytes)
        +find(key) CborReader
        +asInt() / asText() / asBool() / asReal()
        +valid() bool
    }
    class BleService {
        +init(EventQueue)
        +enable(uint32 timeoutMs)
        +disable()
        +state() BleState
        +passkey() uint32
        +hasOwner() bool
        +takeRequest(bytes) bool
        +send(bytes, int id)
        +releaseOwner()
    }
    class CommandHandler {
        +handle(bytes request) Reply
        +statusEvent() bytes
    }
    class BoxController {
        -onBle(Event)
        -publishStatus()
    }
    BleService ..> CborWriter : Teile
    CommandHandler ..> CborReader
    CommandHandler ..> CborWriter
    BoxController --> BleService
    BoxController --> CommandHandler
    CommandHandler --> GameEngine
    CommandHandler --> LockController
```

Threads: NimBLE läuft in seinem eigenen Host-Task. Er führt **nichts** aus, sondern legt eine Anfrage in ein Fach (höchstens eine, sonst `busy`) und reiht `BleRequest` ein. Der BoxController holt sie ab, lässt den CommandHandler antworten und sendet die Antwort über `BleService::send` (Notify, aus dem Ablauf-Task erlaubt). Kopplung und Verbindung melden sich als Events `BlePasskey`, `BleConnected`, `BleDisconnected`, `BleTimeout`.

| Teil | Schicht | Aufgabe |
|---|---|---|
| `CborWriter`, `CborReader` | core | kleines CBOR nach RFC 8949: Maps, Arrays, Texte, Byte-Strings, Ganzzahlen, Kommazahlen (Half/Single/Double lesen, Double schreiben), bool, null. Nur feste Längen. Auf dem Mac getestet |
| `BleService` | services | NimBLE: Werbung, Koppeln (Secure Connections, Box zeigt die PIN), Bonding im NVS, Besitzerregel (mit Besitzer keine neue Kopplung), GATT-Service, Notify mit Aufteilen großer Antworten |
| `CommandHandler` | app | Befehle aus BLE-Protokoll 3 ausführen. Läuft im Ablauf-Task und darf deshalb GameEngine, LockController und Storage direkt nutzen |
| BoxController | app | Bluetooth beim Einschalten mit ≥ 3 s Halten, Bildschirme „Bluetooth an“, PIN, „Verbunden“. Während der Verbindung keine Messungen und kein Auto-Aus |

### 2.10 Schritt 5b: Parameter, Protokoll, GPS-Test, Servo einstellen

Feinentwurf 30.11.2026, Befehle aus [BLE-Protokoll](BLE-Protokoll.md) 3 und 4.

| Teil | Änderung |
|---|---|
| `Params` | Ein einziges Objekt in `main.cpp`, BoxController und LockController halten **Verweise** darauf (bisher hatte der BoxController eine Kopie, die Endlagen im LockController hätten Änderungen nicht gesehen). Neu: `yards`, `bleName`. Formatversion im NVS 2 |
| `ParamsCodec` (core) | `Params` ↔ CBOR-Map mit den Schlüsseln aus Protokoll 4, Prüfung der Wertebereiche. Eine fehlerhafte Teilmenge ändert nichts (alles oder nichts). Auf dem Mac getestet |
| `Servo` (hal) | Neu `beginLive()` / `setLive(us)` / `endLive()` für das Einstellen: 5 V bleiben an, der Servo folgt dem Schieberegler |
| BoxController | `afterServo()`: nach jeder Servobewegung das Display komplett neu starten (`Display::restart`) und neu zeichnen. Während des Live-Einstellens wird das Display **nicht** beschrieben (Rev 1: I²C gestört, solange der Boost läuft). Der Bildschirm „Servo einstellen“ steht vorher, danach Neustart des Displays |
| Befehle | `getConfig`, `setConfig` (speichert und wendet sofort an: Helligkeit, Drehung, Lautstärke, LED, Auto-Aus, Sprache, Name), `logRead {from, count ≤ 50}`, `logClear`, `gpsTest {on}` (Ereignis `gps` jede Sekunde), `servoMove`, `servoSave`, `servoTest`, `servoEnd`, `test {what}` |

### 2.11 Schritt 5c: Abenteuer übertragen, Simulation per App

Feinentwurf 30.11.2026, Protokoll: [BLE-Protokoll](BLE-Protokoll.md) 3 und 5.

```mermaid
classDiagram
    direction LR
    class AdventureCodec {
        +decode(bytes, Adventure, DecodeError)$ bool
        +encode(Adventure)$ bytes
        +parseIsoTime(text, UtcTime, int16 offsetMin)$ bool
    }
    class AdventureStore {
        +load(Adventure) bool
        +begin(size, crc32) bool
        +write(offset, bytes) bool
        +received() size
        +commit(Adventure, DecodeError) bool
        +save(bytes) bool
    }
    class BleService {
        +beginBulk(size)
        +takeBulk(bytes) bool
    }
    AdventureStore ..> AdventureCodec
    BoxController --> AdventureStore
    BoxController --> BleService
```

| Teil | Schicht | Aufgabe |
|---|---|---|
| `AdventureCodec` | core | CBOR mit den Schlüsseln des App-JSON (`Adventure.toJson()`) ↔ `Adventure`. Unbekannte Schlüssel (Karten, Medien, Finale) werden übergangen. Prüft: 1–10 Wegpunkte, Breite/Länge gültig, Radius 10–2000 m, Texte passen in die Puffer und in den Zeichenvorrat der Box. Zeiten als ISO 8601 mit Offset, der Offset bleibt für die Anzeige. Auf dem Mac getestet, auch Hin und Zurück |
| `BleService` | services | Puffer für `bulk`: `beginBulk(size)` legt ihn an (bis 32 KB, PSRAM), der Host-Task schreibt die Blöcke an ihren Offset, der Ablauf-Task holt das Ganze mit `takeBulk()` |
| `AdventureStore` | services | Datei `/data/adv.cbor` auf LittleFS: erst `adv.tmp` schreiben, CRC und Inhalt prüfen, dann umbenennen. Beim Start laden. Fehlt die Datei, ist „Kein Abenteuer“ geladen |
| Simulation | app | `simulate {lat, lon, mode}` setzt die Position, `trigger` oder ein kurzer Tastendruck wertet aus (`show` = Preview, `play` = Free). Display mit „SIMULATION“ oben, Ergebnis als Ereignis `result` an die App, Protokolleinträge mit Kennzeichen „Simulation“. Endet beim Trennen |

Das fest eingebaute Test-Abenteuer bleibt für die Entwicklung: Der Konsolenbefehl `testadv` schreibt es wie eine Übertragung in den Speicher. Ohne gespeichertes Abenteuer zeigt die Box „Kein Abenteuer geladen“.

## 3. Sequenzdiagramme

### 3.1 Einschalten und Spielzug

```mermaid
sequenceDiagram
    autonumber
    actor Spieler
    participant BTN as MainButton
    participant BC as BoxController
    participant ST as Storage
    participant GE as GameEngine
    participant GPS as Gps
    participant SCR as Screens
    participant LOG as ActivityLog
    participant PM as PowerManager

    Spieler->>BTN: drückt Taster (Gerät startet)
    Note over BC: Bootloader-Hook hält POWER_HOLD
    BC->>ST: loadParams(), loadGameState(), loadAdventure()
    BC->>GE: GameEngine(adventure), setState(state)
    BC->>SCR: message(start des aktiven Wegpunkts)
    BC->>SCR: searching(...)
    loop bis Fix gut genug (max. 3 min)
        GPS-->>BC: GpsUpdate(fix)
        BC->>SCR: searching(fix, Restzeit)
    end
    BC->>BC: 5 Positionen mitteln (GeoMath.average)
    BC->>GE: evaluate(pos, utc)
    GE-->>BC: EvalResult
    alt Versuch gezählt / Zustand geändert
        BC->>ST: saveGameState(state)
    end
    BC->>LOG: append(Eintrag)
    BC->>SCR: result(EvalResult)
    BC->>PM: activity()
    alt Taster kurz
        BTN-->>BC: ButtonShort → neue Messung (zurück zu 5)
    else Taster lang
        BTN-->>BC: ButtonLong
        BC->>PM: shutdown(Taster)
    else 30 s nichts
        PM-->>BC: tick() = Shutdown
        BC->>PM: shutdown(Zeit)
    end
```

### 3.2 Letzter Wegpunkt erreicht → Box öffnet

```mermaid
sequenceDiagram
    autonumber
    participant BC as BoxController
    participant GE as GameEngine
    participant ST as Storage
    participant SCR as Screens
    participant BZ as Buzzer
    participant LC as LockController
    participant SV as Servo
    participant PM as PowerManager

    BC->>GE: evaluate(pos, utc)
    GE-->>BC: EvalResult(Finished, openBox = true)
    BC->>ST: saveGameState(finished = true)
    Note right of BC: zuerst speichern, dann bewegen:<br/>bei Abbruch bleibt „finished“ und<br/>der nächste Start öffnet erneut
    BC->>SCR: message(reached) 3,5 s
    BC->>BZ: play(Fanfare)
    BC->>LC: open(GameFinished)
    LC->>SV: moveTo(servoOpenUs, 600 ms)
    alt Spannung eingebrochen
        SV-->>LC: MoveResult(Brownout)
        LC->>SV: moveTo(servoOpenUs, 600 ms) – 2. Versuch
    end
    SV-->>LC: ok, 5 V aus
    LC-->>BC: true
    BC->>SCR: Schlussnachricht
    BC->>PM: activity()
```

### 3.3 Bluetooth aktivieren und erstes Koppeln (Besitzer)

```mermaid
sequenceDiagram
    autonumber
    actor Besitzer
    participant BTN as MainButton
    participant BC as BoxController
    participant BLE as BleService
    participant ST as Storage
    participant SCR as Screens
    participant LED as LedRing
    participant App

    Besitzer->>BTN: einschalten, ≥ 3 s halten
    BTN-->>BC: heldSinceBoot ≥ 3 s
    BC->>BLE: enable(60 s)
    BC->>LED: setPattern(BlinkFast)
    BC->>SCR: bleStatus(Advertising)
    App->>BLE: verbinden
    alt noch kein Besitzer
        BLE->>BC: BlePasskey(123456)
        BC->>SCR: blePairing(123456)
        Besitzer->>App: PIN eingeben
        App->>BLE: Pairing (Secure Connections)
        BLE->>ST: Bond speichern, Besitzer = dieses Handy
    else Besitzer bekannt
        BLE->>BLE: Bond prüfen
        Note over BLE: fremdes Handy → trennen
    end
    BLE-->>BC: BleConnected
    BC->>LED: setPattern(BlinkSlow)
    BC->>SCR: bleStatus(Connected)
    Note over BC: Tastendrücke zählen jetzt nicht als Versuch
```

### 3.4 Abenteuer übertragen und verriegeln

```mermaid
sequenceDiagram
    autonumber
    participant App
    participant BLE as BleService
    participant CH as CommandHandler
    participant ST as Storage
    participant BC as BoxController
    participant PM as PowerManager
    participant LC as LockController
    participant SCR as Screens
    participant BZ as Buzzer

    App->>BLE: Adventure: Start(Größe, CRC)
    BLE->>CH: onAdventureChunk(Header)
    CH->>ST: beginAdventureWrite(size, crc)
    loop Blöcke
        App->>BLE: Adventure: Block(offset, daten)
        BLE->>CH: onAdventureChunk(...)
        CH->>ST: writeAdventureChunk(...)
    end
    App->>BLE: Adventure: Ende
    CH->>ST: commitAdventure() – CRC prüfen, umbenennen
    CH->>BC: Event AdventureReceived
    BC->>ST: saveGameState(Ready, Wegpunkt 1)
    App->>BLE: Control: Verriegeln (neu starten)
    BLE->>CH: onControl
    CH->>BC: Event Command(Lock, Restart)
    BC->>PM: canLock()?
    alt Akku < 3,5 V
        BC->>SCR: „Erst laden“
        BC-->>App: Fehler LowBattery
    else ok
        BC->>LC: lockWithCountdown(Restart)
        loop 10 … 1 s
            LC->>SCR: lockCountdown(n)
            LC->>BZ: play(Tick)
        end
        LC->>BZ: play(LockDouble)
        LC->>LC: Servo → servoClosedUs
        BC->>ST: saveGameState(…)
        BC-->>App: ok
    end
```

### 3.5 Besitzer öffnet per App und verriegelt wieder

```mermaid
sequenceDiagram
    autonumber
    participant App
    participant CH as CommandHandler
    participant BC as BoxController
    participant LC as LockController
    participant ST as Storage
    participant SCR as Screens

    App->>CH: Control: Öffnen
    CH->>BC: Command(Open)
    BC->>ST: saveGameState(openedByOwner = true)
    BC->>LC: open(Owner)
    BC->>SCR: „Vom Besitzer geöffnet“
    Note over BC: Spielstand bleibt erhalten,<br/>keine Versuche zählen
    App->>CH: Control: Verriegeln (fortsetzen | neu starten)
    CH->>BC: Command(Lock, mode)
    BC->>LC: lockWithCountdown(mode)
    alt fortsetzen
        BC->>ST: saveGameState(openedByOwner = false)
    else neu starten
        BC->>ST: saveGameState(reset), ActivityLog.clear()
    end
```

### 3.6 Firmware-Update über Bluetooth

```mermaid
sequenceDiagram
    autonumber
    participant App
    participant CH as CommandHandler
    participant OTA as OtaUpdater
    participant PM as PowerManager
    participant BC as BoxController
    participant Boot as Bootloader

    App->>CH: Control: OTA-Start(Größe, SHA-256)
    CH->>PM: Akku ≥ 3,6 V oder USB?
    CH->>OTA: begin(size, sha)
    CH->>PM: setOtaActive(true) – kein Auto-Aus
    loop Blöcke
        App->>CH: OTA-Block(offset, daten)
        CH->>OTA: write(...)
    end
    App->>CH: OTA-Ende
    CH->>OTA: finish() – Hash prüfen, Boot-Slot setzen
    OTA-->>App: ok, Neustart
    CH->>BC: Command(Reboot)
    BC->>Boot: esp_restart()
    Boot->>Boot: Hook: POWER_HOLD high
    Boot->>BC: neue Firmware startet (auf Probe)
    BC->>OTA: confirmIfPending() nach Selbsttest
    alt Selbsttest ok
        OTA->>OTA: als gültig markieren
    else Absturz / Test fehlgeschlagen
        Boot->>Boot: Rollback auf alte Firmware
    end
```

### 3.7 Ausschalten (Taster lang, Auto-Aus, Akku leer)

```mermaid
sequenceDiagram
    autonumber
    actor Spieler
    participant BTN as MainButton
    participant BC as BoxController
    participant PM as PowerManager
    participant BZ as Buzzer
    participant SCR as Screens
    participant HW as PowerHw

    alt Taster lang
        Spieler->>BTN: hält Taster
        BTN-->>BC: ButtonLongHeld (nach 2 s)
        BC->>BZ: play(LongPress)
        BC->>SCR: holdToPowerOff() „Loslassen“
        Spieler->>BTN: lässt los
        BTN-->>BC: ButtonLong
    else Auto-Aus oder Akku leer (nur am Akku)
        BC->>PM: tick(now) bei jedem Tick
        PM-->>BC: WarnAutoOff (10 s vorher)
        BC->>BZ: play(Warning)
        PM-->>BC: Shutdown, shutdownReason()
    end
    BC->>BZ: play(PowerOff)
    BC->>SCR: poweringOff(Grund), 0,6 s
    BC->>BC: Display leeren und aus, waitIdle()
    BC->>PM: shutdown(Grund)
    PM->>HW: hold(false)
    alt kein USB
        PM->>HW: deepSleepUntilButton(), Versorgung fällt ab
    else USB über JP3
        Note over PM: 3 s warten, Gerät bleibt an
        PM->>HW: hold(true)
        PM-->>BC: kehrt zurück, Status anzeigen
    end
```

## 4. Dokumentation im Code

- **Einheitlicher Dateikopf** in jeder Datei:
  ```cpp
  /**
   * @file    game_engine.hpp
   * @brief   Spielregeln der YARC-Box: Auswertung einer Position gegen den
   *          aktiven Wegpunkt (Entfernung, Zeitfenster, Versuche).
   * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
   * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
   */
  ```
- **Jede Klasse und jede öffentliche Methode** mit Doxygen-Kommentar: Zweck, Parameter, Rückgabe, Nebenwirkungen (z. B. „schreibt NVS“, „blockiert 600 ms“), Thread (Ablauf-Task, GPS-Task, BLE-Task).
- **Wichtige Zeilen** kommentiert, besonders Hardware-Eigenheiten von Rev 1 (z. B. „I²C erst 400 ms nach 5 V aus“).
- Sprache der Kommentare: Deutsch. Bezeichner im Code: Englisch.

## 5. Umsetzungsstand

| Schritt | Stand | Inhalt im Code |
|---|---|---|
| 1 Gerüst | **auf der Platine geprüft 29.11.2026** | `firmware/yarc_box`: Partitionstabelle, Bootloader-Hook, `drivers` (sh1106 mit Drehung), hal (`PowerHw`, `Display`, `Buzzer`, `MainButton`, `BootButton`, `EventQueue`, `Debouncer`), services (`PowerManager`, `Params` mit Standardwerten), app (`Screens`, `BoxController`) |
| 2 Schrift und Texte | **gebaut 29.11.2026**, auf der Platine noch nicht geprüft | Pixelschriften Spleen 8×16 und misc-fixed 5×8 (`fonts/`, `tools/gen_fonts.py` → `drivers/pixel_fonts.c`), Texttabelle `texts/box_texts.tsv` (`tools/gen_texts.py` → `core/box_texts.hpp`, optional `box_texts.dart` der App), core (`Lang`, `TextCatalog`), `utf8.hpp` in drivers |
| 3 Spiellogik | **auf dem Mac getestet 29.11.2026** (37 Tests, Werte mit der App abgeglichen) | core: `Adventure`, `GameState`, `GameEngine`, `GameTexts`, `DistanceFormat`, `TimeFormat`, `GeoMath`, `RescueCodeInput`, `FixedString`, `UtcTime`; Tests in `test/host` |
| 4a Spielablauf | **auf der Platine geprüft 29.11.2026** (GPS simuliert). Testskript auf dem Mac durchgespielt (43 Tests) | core: `NmeaParser`, `GpsMeasurement`, `GpsFix`; hal: `Gps` (mit Simulation), `LedRing`, Spieltöne im `Buzzer`; app: `BoxController` mit Spielablauf, `Screens` (Titel, Zeilen, Suche), `TestAdventure`, `SimScript`, `DebugConsole` |
| 4b Speicher | **auf der Platine geprüft 29.11.2026** (nach Behebung des Stacküberlaufs) | core: `AdventureId`, `LogEntry`, `LogRing`; services: `Storage` (NVS), `ActivityLog` (LittleFS, Komponente `joltwallet/littlefs` 1.22); Konsole `state`, `reset` leert das Protokoll |
| 4c Schloss | **auf der Platine geprüft 29.11.2026** (GPS simuliert) | hal: `Servo`; services: `LockController`, Schlossstatus im NVS; app: Verriegel-Countdown (BOOT kurz), Öffnen am Ende, Rettungscode-Eingabe, Konsole `lock`, `open`, `service` |
| 5a Bluetooth | **auf der Platine geprüft 30.11.2026**: Werbung, Koppeln mit PIN (Mac als Besitzer), `setTime`, `info` (geteilte Antwort), `status`, `open`, `lock continue/restart` mit Countdown-Ereignissen, fremdes Handy (iPhone) abgewiesen, `release` und neues Koppeln. Dazu das Reset-Menü (BOOT 10 s, Firmware-Konzept 2.3), aus Schritt 7 vorgezogen, „Besitzer löschen“ auf der Platine geprüft | core: `CborWriter`/`CborReader`; services: `BleService` (NimBLE); app: `ble_commands.cpp`, Bildschirme „Bluetooth an“/PIN/„Verbunden“, Konsole `ble`; Werkzeug `tools/yarc_ble.py` |
| 5b Parameter, Protokoll, Servo | **auf der Platine geprüft 30.11.2026** | core: `Params` (aus services), `ParamsCodec`; drivers: `volume.hpp`; hal: Servo live; app: `afterServo()` (Display-Neustart nach jeder Servofahrt), Befehle `getConfig`, `setConfig`, `logRead`, `logClear`, `gpsTest`, `test`, `servoMove/Save/Test/End` |
| 5c Abenteuer, Simulation | **auf der Platine geprüft 30.11.2026** | core: `AdventureCodec` (CBOR ↔ Abenteuer, ISO-Zeiten), `charset.hpp`; services: `AdventureStore` (LittleFS), Bulk-Empfang im `BleService`; app: `adventureBegin/Commit/Read`, `simulate`, `trigger`, `simulateEnd`, Ereignis `result`, Konsole `testadv`. Ohne gespeichertes Abenteuer „Kein Abenteuer geladen“ |
| 5d App, 6, 7 | offen | – |

Abweichungen von den Diagrammen, bewusst bis Schritt 4:
- `Params` hat noch keine Box-Sprache und keinen BLE-Namen und wird noch nicht gespeichert (Storage folgt in Schritt 4).
- Service- und Statustexte (kleine Schrift) bleiben Deutsch. Systemtexte kommen aus dem TextCatalog in der Box-Sprache.
- BOOT kurz verriegelt (4c), den Service-Status zeigt der Konsolenbefehl `service`. Die Sprachprobe aus Schritt 2 ist entfernt. Die Box-Sprache bleibt Deutsch, bis die App sie setzt (Schritt 5).
- Stack des Ablauf-Tasks (app_main) auf 8 KB erhöht (`CONFIG_ESP_MAIN_TASK_STACK_SIZE`), wegen der Textzeilen im Ablauf-Task.
- **Große Objekte nie als Kopie auf dem Stack:** `Adventure` hat ca. 9,5 KB. `a = Adventure{}` in 4b ließ den Stack überlaufen und zerstörte die Partitionsliste von ESP-IDF. Folge: Jedes NVS-Schreiben galt als „gefährlich“, `abort()`, Absturzschleife. Behoben mit `Adventure::clear()`. Dazu zwei Schutzmaßnahmen: Watchpoint am Stackende (`CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK`) meldet Überläufe sofort, und gefährliche Flash-Schreibzugriffe geben einen Fehler zurück statt abzubrechen (`CONFIG_SPI_FLASH_DANGEROUS_WRITE_FAILS`).
- BLE: Ein gekoppeltes Handy verschlüsselt oft selbst, bevor der Verbindungs-Rückruf läuft. `BleService` prüft deshalb erst, ob die Verbindung schon sicher ist (sonst zweiter Sicherheitsablauf, Trennung nach 10 s).
- **Servo-Anfahren (04.12.2026, Firmware 0.5.4–0.5.6):** 5 V an, 100 ms warten (Rev 1: ca. 50 ms Anstieg), Pulse mit frischem Timer-Takt, sofort losfahren. Pulse nie abschneiden: Pause und Ende über Tastverhältnis 0 statt `ledc_stop()`. Beim Live-Einstellen pausiert das Signal 0,8 s nach jeder Änderung (kein Zittern). Entwicklerbefehl `servoTiming` zum Ausprobieren, `servoTestDone` meldet VSYS vorher und Minimum. Restliches Zittern am Akku kommt von der Versorgung (Rev2-Aenderungen.md).
- Nach jeder Servobewegung startet das Display komplett neu (`afterServo()`, umgesetzt in 5b). Das bloße Neusenden des Bildes reichte bei Rev 1 nicht immer.
- **Vorgemerkt für die App (5d):** Bei geschafftem Spiel (`phase: finished`) nur „Verriegeln und neu starten“ anbieten. `continue` hält den Zustand „geschafft“.
- Rev 1: Beim Fahren des Servos bricht die USB-Verbindung des ESP ab (Störung durch den 5-V-Wandler), Konsole und Flashen gehen erst nach USB-Neustecken oder RESET wieder. Die Box selbst läuft weiter.
- GPS-Modul: noch keine UBX-Einstellung (Fußgänger-Modus, nur GGA/RMC/GSA). Kommt mit dem ersten Test draußen.
- Warnung vor dem Auto-Aus: 10 s vorher zwei Töne (bei 30 s Auto-Aus).
- `AdventureCodec` fehlt noch (Schritt 5, mit dem BLE-Protokoll). Schritt 4 nutzt ein fest eingebautes Test-Abenteuer.
- Abweichungen von der App, bewusst: Französischer Tausendertrenner ist U+00A0 statt U+202F (nicht in der Schrift der Box). Zu lange Wörter in Nachrichten werden hart geteilt.
- Ortszeit für Zeitfenster: Offset aus dem ISO-Zeitpunkt der Planung (z. B. „+01:00“), keine Zeitzonen-Datenbank. Yards statt Fuß kommen als Parameter vom Aufrufer (App: Region des Handys).

