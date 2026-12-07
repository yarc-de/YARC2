/**
 * @file    gps.hpp
 * @brief   GPS-Modul an J5 (UART1) oder simuliertes GPS, meldet jede Sekunde
 *          einen Fix als Event.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Ein Task liest die NMEA-Daten (NmeaParser) und reiht nach jedem GGA-Satz
 * `GpsUpdate` ein. In der Simulation (Schritt 4a, später auch für die
 * Simulation per App) erzeugt derselbe Task die Fixes aus gesetzter Position,
 * Uhrzeit und Qualität. Den neuesten Fix holt der Ablauf-Task mit latest().
 * Thread: latest() und sim*() aus beliebigen Tasks, geschützt durch einen Spinlock.
 */
#pragma once
#include <cstdint>

#include "event_queue.hpp"
#include "freertos/FreeRTOS.h"
#include "gps_fix.hpp"
#include "nmea_parser.hpp"

namespace yarc {

/** Qualität der simulierten Fixes. */
enum class SimQuality : uint8_t {
    Good, ///< 8 Satelliten, HDOP 1,0, 3D
    Bad,  ///< Fix mit 4 Satelliten, HDOP 3,5 → „GPS zu ungenau“
    None, ///< kein Fix → „Kein GPS“
};

class Gps {
public:
    /** Dauer der simulierten Satellitensuche nach simRestartAcquisition(). */
    static constexpr uint32_t kSimAcquireMs = 3000;

    /**
     * @brief UART1 (9600 Baud, NEO-6M-Standard) einrichten und den Task starten.
     * @param queue Ziel für GpsUpdate
     */
    void start(EventQueue &queue);

    /** @brief Neuester Fix (Kopie). */
    GpsFix latest() const;

    /** @brief Zwischen echtem und simuliertem GPS umschalten. */
    void setSimulated(bool on);
    bool simulated() const { return simulated_; }

    /** @brief Simulierte Position setzen (gilt ab dem nächsten Fix). */
    void simSetPosition(const GeoPoint &pos);
    /** @brief Simulierte Qualität setzen. */
    void simSetQuality(SimQuality q);
    SimQuality simQuality() const { return simQuality_; }
    /** @brief Simulierte Uhrzeit setzen, sie läuft ab jetzt mit der echten Zeit weiter. */
    void simSetTime(UtcTime t);
    /** @brief Aktuelle simulierte Uhrzeit. */
    UtcTime simTime() const;
    /** @brief Simulierte Satellitensuche neu beginnen (bei jeder Messung, wirkt wie ein Kaltstart). */
    void simRestartAcquisition();

    /** @brief Zähler der echten NMEA-Daten (Service-Anzeige). */
    uint32_t sentences() const { return parser_.sentences(); }

private:
    static void taskEntry(void *self); ///< FreeRTOS-Task
    void runReal();                    ///< UART lesen, bis auf Simulation umgeschaltet wird
    void runSimulated();               ///< einen simulierten Fix erzeugen
    void publish(const GpsFix &fix);   ///< Fix übernehmen und Event einreihen

    EventQueue *queue_ = nullptr;
    NmeaParser parser_;
    mutable portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
    GpsFix latest_;
    volatile bool simulated_ = true;
    GeoPoint simPos_{50.9413, 6.9583};
    volatile SimQuality simQuality_ = SimQuality::Good;
    UtcTime simTimeBase_ = 0;   ///< gesetzte Uhrzeit
    uint32_t simTimeSetMs_ = 0; ///< wann sie gesetzt wurde
    uint32_t simAcquireMs_ = 0; ///< Beginn der simulierten Suche
    uint32_t noise_ = 12345;    ///< Zufallsfolge für kleine Positionsschwankungen
};

} // namespace yarc
