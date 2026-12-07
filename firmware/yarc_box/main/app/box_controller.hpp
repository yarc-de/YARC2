/**
 * @file    box_controller.hpp
 * @brief   Ablauf-Task der Box: liest die EventQueue und entscheidet alles
 *          (Spielablauf, Anzeige, Töne, LED, Ausschalten).
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Schritt 4: Spielablauf nach Firmware-Konzept 3.2 mit GPS-Messung (echt
 * oder simuliert), Tönen und LED, Spielstand im NVS, Protokoll auf LittleFS,
 * Schloss mit Verriegel-Countdown und Rettungscode. Bluetooth folgt in
 * Schritt 5. Zustände: Architektur 2.6–2.8.
 */
#pragma once
#include <atomic>
#include <cstdint>

#include "activity_log.hpp"
#include "adventure.hpp"
#include "adventure_store.hpp"
#include "ble_service.hpp"
#include "boot_button.hpp"
#include "buzzer.hpp"
#include "display.hpp"
#include "esp_timer.h"
#include "event_queue.hpp"
#include "game_engine.hpp"
#include "game_texts.hpp"
#include "gps.hpp"
#include "gps_measurement.hpp"
#include "led_ring.hpp"
#include "lock_controller.hpp"
#include "main_button.hpp"
#include "params.hpp"
#include "power_hw.hpp"
#include "power_manager.hpp"
#include "rescue_code_input.hpp"
#include "screens.hpp"
#include "storage.hpp"
#include "test_adventure.hpp"

namespace yarc {

/** Verweise auf alle Teile, die der BoxController steuert. Lebensdauer: ganze Laufzeit. */
struct BoxParts {
    EventQueue &queue;
    PowerHw &powerHw;
    PowerManager &power;
    Display &display;
    Buzzer &buzzer;
    MainButton &mainButton;
    BootButton &bootButton;
    Gps &gps;
    LedRing &led;
    SimScript &simScript;
    Storage &storage;
    ActivityLog &log;
    LockController &lock;
    BleService &ble;
    Servo &servo;
    AdventureStore &advStore;
};

class BoxController {
public:
    static constexpr uint32_t kTickMs = 100;          ///< Takt des Tick-Events
    static constexpr uint32_t kSplashMs = 1500;       ///< Startbild „YARC 2.0“
    static constexpr uint32_t kTitleMs = 3000;        ///< Titel beim ersten Einschalten
    static constexpr uint32_t kIdleMs = 3000;         ///< Startnachricht vor der Messung
    static constexpr uint32_t kReachedMs = 3500;      ///< „Erreicht“ (Firmware-Konzept 3.2)
    static constexpr uint32_t kRefreshMs = 1000;      ///< Service-Status und Suche neu zeichnen
    static constexpr uint32_t kSimTimeoutMs = 30000;  ///< Zeitgrenze der Messung in der Simulation
    static constexpr int kLockCountdownS = 10;        ///< Verriegel-Countdown (Firmware-Konzept 3.4)
    static constexpr uint32_t kInfoMs = 3000;         ///< Hinweis (abgebrochen, falscher Code …)
    static constexpr uint32_t kBleHoldMs = 3000;      ///< Taster beim Einschalten so lange halten = Bluetooth an (2.1)
    static constexpr uint32_t kBleWaitMs = 60000;     ///< ohne Verbindung danach wieder aus (2.1)
    static constexpr int kProtocolVersion = 1;        ///< BLE-Protokoll.md
    static constexpr uint32_t kMenuTimeoutMs = 20000; ///< Reset-Menü ohne Eingabe schließen
    static constexpr uint32_t kServoLiveTimeoutMs = 60000; ///< Einstellen ohne Befehl: Servo aus (Akku, Wärme)
    static constexpr uint32_t kLedTestMs = 3000;      ///< LED-Test

    /**
     * @param parts     Hardware und Dienste
     * @param params    Parameter (Verweis: Änderungen per App gelten sofort, auch im LockController)
     * @param adventure aktives Abenteuer, muss die ganze Laufzeit gültig bleiben. Wird bei
     *                  einer Übertragung ersetzt (gleiches Objekt, neuer Inhalt).
     */
    BoxController(const BoxParts &parts, Params &params, Adventure &adventure);

    /**
     * @brief Hauptschleife. Startet den Tick-Timer und verarbeitet Events.
     * Kehrt nie zurück. Thread: läuft im main-Task von app_main.
     */
    [[noreturn]] void run();

private:
    /** Bildschirm bzw. Abschnitt des Ablaufs. */
    enum class Screen : uint8_t {
        Splash,    ///< „YARC 2.0“ mit Version
        Title,     ///< Titel des Abenteuers (nur beim ersten Einschalten)
        Idle,      ///< Startnachricht des Wegpunkts, dann Messung
        Searching, ///< GPS-Messung läuft
        Result,    ///< Ergebnis steht, Taster kurz = neue Messung
        Reached,   ///< „Erreicht“, zeitgesteuert
        NextIdle,  ///< autoNext: Startnachricht des neuen Wegpunkts, dann Auswertung
        Static,    ///< Text ohne Messung (gesperrt, geöffnet, kein Abenteuer)
        Service,   ///< Service-Status (BOOT kurz)
        HoldToOff, ///< Haupttaster wird gehalten
        ResetMenu, ///< BOOT 10 s: Besitzer löschen / Alles löschen / Abbrechen (2.3)
        LockCountdown, ///< „Box verriegelt in n s“
        Info,      ///< Hinweis für kInfoMs, danach Spiel oder Aus (infoThenOff_)
        Rescue,    ///< Eingabe des Rettungscodes
        BleWaiting,   ///< Bluetooth sichtbar, wartet auf das Handy
        BlePin,       ///< Kopplung: PIN anzeigen
        BleConnected, ///< Besitzer verbunden, Box führt nur App-Befehle aus
        ServoAdjust,  ///< Servo einstellen per App: 5 V an, Display wird nicht beschrieben
        SimResult,    ///< Simulation per App: Ergebnis mit „SIMULATION“ oben
    };

    void handle(const Event &ev);         ///< ein Event verarbeiten
    void onTick(uint32_t nowMs);          ///< Tick: Auto-Aus, Zeitabläufe, Anzeige
    void onShortPress();                  ///< Haupttaster kurz, je nach Bildschirm
    void enter(Screen screen);            ///< Bildschirm wechseln und zeichnen
    void redraw();                        ///< aktuellen Bildschirm neu zeichnen
    bool timed() const;                   ///< Bildschirm läuft von selbst weiter (kein Auto-Aus)

    void enterGame();                     ///< nach dem Start: je nach Phase Idle oder Static
    void startMeasurement();              ///< Messung beginnen (Simulation: Skriptschritt anwenden)
    void onMeasurement(GpsMeasurement::State st); ///< Messung fertig oder gescheitert
    void showOutcome(const EvalResult &r); ///< Ergebnis anzeigen, Ton und LED
    void showGpsError(TextId first, TextId second); ///< „Kein GPS“ / „GPS zu ungenau“, zählt nicht

    void persist();                       ///< Spielstand speichern, falls geändert
    void logResult(const EvalResult &r, bool simulated = false); ///< Auswertung ins Protokoll
    void dump();                          ///< Spielstand und Protokoll ins Log (Konsole)
    void startLockCountdown();            ///< BOOT kurz: Countdown beginnen (oder „Erst laden“)
    void finishLock();                    ///< Countdown abgelaufen: verriegeln
    void showInfo(TextId a, TextId b, bool thenOff); ///< Hinweis in der Box-Sprache, b = Count: einzeilig
    void submitRescue();                  ///< langer Druck in der Code-Eingabe: prüfen
    void runResetChoice();                ///< Auswahl im Reset-Menü ausführen
    void openLock();                      ///< Schloss öffnen, danach Display neu starten
    LockResult closeLock();               ///< Schloss verriegeln, danach Display neu starten
    void afterServo();                    ///< Rev 1: Display nach jeder Servobewegung komplett neu starten
    void applyParams();                   ///< Parameter auf Display, Töne, LED, Auto-Aus, Sprache, Name anwenden
    void endServoLive();                  ///< Servo einstellen beenden
    void sendGpsEvent();                  ///< gpsTest: aktuellen Fix als Ereignis senden
    /**
     * @brief Neues Abenteuer prüfen, speichern und aktivieren (Spiel auf Anfang).
     * @param cbor  Abenteuer als CBOR
     * @param error bei Fehler der Grund (Feld oder „storage“)
     */
    bool installAdventure(const std::string &cbor, std::string &error);
    void simTrigger();                    ///< Simulation: Position auswerten wie ein Tastendruck

    // ── Bluetooth (ble_commands.cpp) ──
    void startBle();                      ///< Bluetooth an (Langdruck beim Einschalten)
    void stopBle();                       ///< Bluetooth aus, zurück ins Spiel ohne Messung
    void handleBleRequest();              ///< eine Anfrage der App ausführen und beantworten
    void writeStatus(class CborWriter &w); ///< Felder von „status“ (ohne Map-Kopf)
    void publishStatus();                 ///< Ereignis „status“ senden, falls verbunden
    void sendEvent(const char *ev);       ///< einfaches Ereignis ohne Daten
    bool bleConnected() const;            ///< Besitzer verbunden
    UtcTime clockNow() const;             ///< Uhrzeit aus setTime (0 = unbekannt)
    void shutdown(ShutdownReason reason); ///< Anzeige, Ton, dann PowerManager::shutdown
    static void onTickTimer(void *self);  ///< esp_timer-Callback: Tick einreihen (höchstens einer)

    BoxParts p_;
    std::atomic<bool> tickPending_{false}; ///< ein Tick liegt schon in der Queue
    Params &params_;
    Screens screens_;
    GameEngine engine_;
    GpsMeasurement measurement_;
    uint32_t adventureId_ = 0;    ///< Kennung des Abenteuers für den gespeicherten Spielstand
    GameState savedState_;        ///< zuletzt gespeicherter Stand
    RescueCodeInput rescue_;      ///< Eingabe des Rettungscodes
    int countdownLeft_ = 0;       ///< Sekunden bis zum Verriegeln
    uint32_t countdownStepMs_ = 0; ///< Zeitpunkt des letzten Countdown-Schritts
    bool infoThenOff_ = false;    ///< nach dem Hinweis ausschalten statt weiterspielen
    /** Wie nach dem Verriegeln weitergespielt wird. */
    enum class LockMode : uint8_t { Auto, Continue, Restart };
    LockMode lockMode_ = LockMode::Auto; ///< Auto = BOOT: geschafft → neu, sonst fortsetzen
    Adventure &adventure_;        ///< aktives Abenteuer (Inhalt wird bei Übertragung ersetzt)
    uint32_t advSize_ = 0;        ///< laufende Übertragung: Größe
    uint32_t advCrc_ = 0;         ///< laufende Übertragung: CRC32
    bool simActive_ = false;      ///< Simulation per App an (Firmware-Konzept 6.7)
    bool simPlay_ = false;        ///< „mit Spielstand“ statt „nur anzeigen“
    GeoPoint simPos_;             ///< simulierte Position
    UtcTime simUtc_ = 0;          ///< simulierte Zeit (App, für Zeitfenster), 0 = Uhr der Box
    bool gpsTest_ = false;        ///< gpsTest an: Fix jede Sekunde an die App
    uint32_t servoLiveMs_ = 0;    ///< letzter Befehl beim Servo-Einstellen
    uint32_t ledTestUntilMs_ = 0; ///< LED-Test läuft bis dahin (0 = nein)
    int resetChoice_ = 0;         ///< Auswahl im Reset-Menü (0 Besitzer, 1 alles, 2 abbrechen)
    bool bleStarted_ = false;     ///< Bluetooth in dieser Sitzung schon eingeschaltet
    uint32_t bleSinceMs_ = 0;     ///< Beginn der Werbung (60-s-Fenster)
    int64_t clockOffset_ = 0;     ///< UTC − Laufzeit in s, 0 = Uhr nicht gestellt
    esp_timer_handle_t tickTimer_ = nullptr;

    Screen screen_ = Screen::Splash;
    Screen beforeOverlay_ = Screen::Splash; ///< Rückkehr nach Service/HoldToOff/ResetMenu
    uint32_t screenSinceMs_ = 0;  ///< seit wann der Bildschirm steht
    uint32_t lastRedrawMs_ = 0;   ///< letztes Neuzeichnen (Service, Suche)
    DisplayLines shown_;          ///< Zeilen für Idle/Result/Reached/NextIdle/Static
    EvalResult last_;             ///< letzte Auswertung (Reached → autoNext)
    GeoPoint lastPos_;            ///< Position der letzten Messung (autoNext misst damit weiter)
    UtcTime lastTime_ = 0;        ///< UTC der letzten Messung
    uint32_t shortPresses_ = 0;   ///< Zähler für den Service-Status
    uint32_t bootPresses_ = 0;
    const char *lastEvent_ = "-"; ///< letztes Ereignis als Text
};

} // namespace yarc
