/**
 * @file    boot_button.hpp
 * @brief   BOOT-Taster SW2 (IO0) im laufenden Betrieb: kurz und 10 s halten.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * BOOT liegt auf der Platine und ist nur bei offener Box erreichbar. Er dient
 * deshalb als „Besitzer-Taste ohne Handy“: kurz = verriegeln (Schritt 4),
 * 10 s halten = Reset-Menü (Firmware-Konzept 2.3).
 * IO0 ist ein Strapping-Pin: Beim Einschalten gedrückt startet der ROM-
 * Download-Modus, die Firmware läuft dann gar nicht.
 */
#pragma once
#include <cstdint>

#include "debouncer.hpp"
#include "esp_timer.h"
#include "event_queue.hpp"

namespace yarc {

class BootButton {
public:
    static constexpr uint32_t kShortMaxMs = 800;   ///< bis hier „kurz“ (wie Test-App)
    static constexpr uint32_t kHoldMs = 10 * 1000; ///< „halten“ für das Reset-Menü

    /**
     * @brief Pin einrichten und die Abtastung (alle 10 ms) starten.
     * @param queue Ziel für BootShort und BootHold10s
     * Thread: einmal aus app_main. Die Abtastung läuft im esp_timer-Task.
     */
    void start(EventQueue &queue);

private:
    static void onTimer(void *self); ///< esp_timer-Callback, ruft sample()
    void sample();                   ///< einen Abtastwert verarbeiten

    EventQueue *queue_ = nullptr;
    esp_timer_handle_t timer_ = nullptr;
    Debouncer debouncer_;
    uint32_t downMs_ = 0;   ///< Zeitpunkt des Drückens
    bool holdSent_ = false; ///< BootHold10s für diesen Druck gemeldet
};

} // namespace yarc
