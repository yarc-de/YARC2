/**
 * @file    event_queue.hpp
 * @brief   Ereignisse und Ereignis-Queue des Ablauf-Tasks (Architektur 2.5).
 * @layer   hal (unterste Schicht, die Ereignisse erzeugt; von allen
 *          höheren Schichten genutzt)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Alle Meldungen „nach oben“ (Taster, GPS, BLE, Timer) laufen als Event in
 * diese eine Queue. Nur der BoxController liest sie. Damit gibt es keine
 * konkurrierenden Zugriffe auf Display, Servo oder Spielstand.
 */
#pragma once
#include <cstdint>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

namespace yarc {

/** Art eines Ereignisses. Weitere Arten (BLE, Befehle) folgen in Schritt 5. */
enum class EventType : uint8_t {
    Tick,             ///< Timer alle 100 ms: Auto-Aus, Countdown, LED, Anzeige
    ButtonPressStart, ///< Haupttaster gedrückt (entprellt)
    ButtonShort,      ///< Haupttaster nach < 2 s losgelassen
    ButtonLongHeld,   ///< Haupttaster seit 2 s gedrückt (noch nicht losgelassen)
    ButtonLong,       ///< Haupttaster nach ≥ 2 s losgelassen → Ausschalten
    BootShort,        ///< BOOT-Taster kurz (< 0,8 s)
    BootHold10s,      ///< BOOT-Taster 10 s gehalten (Reset-Menü, Firmware-Konzept 2.3)
    GpsUpdate,        ///< neuer GPS-Fix (1 Hz), Inhalt über Gps::latest()
    ResetGame,        ///< Spiel neu starten (nur DebugConsole, Entwicklung)
    DebugDump,        ///< Spielstand und Protokoll ins Log schreiben (nur DebugConsole)
    OwnerOpen,        ///< Besitzer öffnet (Konsole, ab Schritt 5 per App)
    ServiceToggle,    ///< Service-Status ein/aus (Konsole)
    BlePasskey,       ///< Kopplung: PIN anzeigen (BleService::passkey)
    BleConnected,     ///< Besitzer verbunden und authentifiziert
    BleDisconnected,  ///< Verbindung zum Besitzer getrennt
    BleRequest,       ///< Anfrage der App wartet (BleService::takeRequest)
    BleEnable,        ///< Bluetooth einschalten ohne Langdruck (nur DebugConsole)
    InstallTestAdventure, ///< eingebautes Test-Abenteuer speichern und aktivieren (nur DebugConsole)
};

/** Ein Ereignis mit Zeitstempel. */
struct Event {
    EventType type;  ///< Art des Ereignisses
    uint32_t timeMs; ///< Zeitpunkt in ms seit dem Start (esp_timer)
};

/**
 * @brief Thread-sichere Queue für Events (Hülle um eine FreeRTOS-Queue).
 *
 * Schreiben darf jeder Task und der esp_timer-Task, lesen nur der Ablauf-Task.
 * Nicht aus ISRs verwenden.
 */
class EventQueue {
public:
    /** @param depth Anzahl Plätze. Bei voller Queue gehen neue Events verloren. */
    explicit EventQueue(unsigned depth = 32);
    ~EventQueue();
    EventQueue(const EventQueue &) = delete;
    EventQueue &operator=(const EventQueue &) = delete;

    /**
     * @brief Event einreihen, ohne zu warten.
     * @return false, wenn die Queue voll ist (Event verworfen, wird geloggt)
     * Thread: beliebig (nicht ISR).
     */
    bool post(EventType type);

    /**
     * @brief Auf das nächste Event warten.
     * @param out       Ziel für das Event
     * @param timeoutMs Wartezeit, UINT32_MAX = unbegrenzt
     * @return true, wenn ein Event gelesen wurde
     * Thread: nur Ablauf-Task.
     */
    bool wait(Event &out, uint32_t timeoutMs = UINT32_MAX);

private:
    QueueHandle_t queue_; ///< FreeRTOS-Queue mit Elementen vom Typ Event
};

/** @brief Zeit seit dem Start in ms (läuft nach ca. 49 Tagen über). */
uint32_t nowMs();

} // namespace yarc
