/**
 * @file    led_ring.hpp
 * @brief   LED-Ring des Haupttasters (IO21 über N-FET) mit Blinkmustern.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Muster nach Firmware-Konzept 6.4. Ein eigener esp_timer (20 ms) rechnet
 * die Helligkeit, damit „atmen“ auch dann gleichmäßig läuft, wenn der
 * Ablauf-Task beschäftigt ist. PWM über LEDC Timer 2/Kanal 2 (Timer 0 = Servo,
 * Timer 1 = Piezo), wie in der Test-App.
 */
#pragma once
#include <atomic>
#include <cstdint>

#include "esp_timer.h"

namespace yarc {

/** Leuchtmuster des LED-Rings. */
enum class LedPattern : uint8_t {
    Off,         ///< aus
    On,          ///< an (Ergebnis angezeigt)
    Breathe,     ///< atmet, 2 s Periode (GPS-Suche)
    BlinkFast,   ///< 2 Hz (Bluetooth wartet)
    BlinkSlow,   ///< 0,5 Hz (Bluetooth verbunden, Simulation)
    BlinkSecond, ///< 1 Hz (Verriegel-Countdown)
    DoubleFlash, ///< Doppelblitz je Sekunde (Fehler, gesperrt)
};

class LedRing {
public:
    /** @brief PWM einrichten und den Timer starten. LED ist danach aus. */
    void init();

    /** @brief Muster wählen. Thread: beliebig. */
    void setPattern(LedPattern p) { pattern_ = p; }
    LedPattern pattern() const { return pattern_; }

    /** @brief LED abschalten (Parameter ledEnabled), das Muster bleibt gespeichert. */
    void setEnabled(bool on) { enabled_ = on; }

private:
    static void onTimer(void *self); ///< alle 20 ms: Helligkeit setzen
    void set(int permille);          ///< Helligkeit 0–1000

    esp_timer_handle_t timer_ = nullptr;
    std::atomic<LedPattern> pattern_{LedPattern::Off};
    std::atomic<bool> enabled_{true};
    int lastDuty_ = -1; ///< nur bei Änderung neu setzen
};

} // namespace yarc
