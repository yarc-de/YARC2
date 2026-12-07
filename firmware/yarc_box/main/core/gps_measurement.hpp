/**
 * @file    gps_measurement.hpp
 * @brief   Eine Messung nach dem Tastendruck: auf gute Qualität warten,
 *          dann mehrere Positionen mitteln (Firmware-Konzept 6.2, 3.2).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Zeit kommt als Parameter (ms seit Start), damit die Klasse ohne Zeitgeber
 * testbar ist.
 */
#pragma once
#include <cstdint>

#include "gps_fix.hpp"

namespace yarc {

class GpsMeasurement {
public:
    /** Anzahl gemittelter Positionen (eine je Sekunde). */
    static constexpr int kSamples = 5;
    /** Zeitgrenze für die ganze Messung im Spiel (Firmware-Konzept 3.4). */
    static constexpr uint32_t kTimeoutMs = 3 * 60 * 1000;

    enum class State : uint8_t {
        Idle,      ///< keine Messung
        Searching, ///< noch keine gute Position
        Averaging, ///< sammelt Positionen
        Done,      ///< fertig: position() und time() gültig
        NoFix,     ///< Zeitgrenze ohne jeden Fix → „Kein GPS“
        BadFix,    ///< Zeitgrenze, Fix nicht genau genug → „GPS zu ungenau“
    };

    /**
     * @brief Neue Messung beginnen.
     * @param nowMs     aktuelle Zeit
     * @param timeoutMs Zeitgrenze
     * @param quality   Mindestqualität
     */
    void start(uint32_t nowMs, uint32_t timeoutMs, const GpsQuality &quality);

    /** @brief Neuer Fix vom GPS (1 Hz). @return Zustand danach */
    State onFix(const GpsFix &fix, uint32_t nowMs);

    /** @brief Zeitgrenze prüfen (Tick). @return Zustand danach */
    State onTick(uint32_t nowMs);

    State state() const { return state_; }
    bool running() const { return state_ == State::Searching || state_ == State::Averaging; }

    /** @brief Gemittelte Position (nur in Done). */
    GeoPoint position() const { return result_; }
    /** @brief UTC der letzten gemittelten Position (nur in Done). */
    UtcTime time() const { return time_; }
    /** @brief Gesammelte Positionen bisher. */
    int samples() const { return n_; }
    /** @brief Satelliten im letzten Fix (für die Anzeige). */
    uint8_t lastSatellites() const { return lastSats_; }
    /** @brief HDOP im letzten Fix (für die Anzeige). */
    float lastHdop() const { return lastHdop_; }
    /** @brief Sekunden bis zur Zeitgrenze (für die Anzeige). */
    int secondsLeft(uint32_t nowMs) const;

private:
    /** Messung beenden: Mittelwert bilden. */
    void finish();

    State state_ = State::Idle;
    GpsQuality quality_;
    uint32_t startMs_ = 0;
    uint32_t timeoutMs_ = kTimeoutMs;
    bool sawFix_ = false; ///< irgendein Fix während der Messung
    GeoPoint samples_[kSamples];
    int n_ = 0;
    GeoPoint result_;
    UtcTime time_ = 0;
    uint8_t lastSats_ = 0;
    float lastHdop_ = 99.9f;
};

} // namespace yarc
