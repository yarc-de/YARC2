/**
 * @file    main_button.hpp
 * @brief   Haupttaster (J3, IO16): Entprellung, kurz/lang, Druck vom
 *          Einschalten. Meldet Ereignisse an die EventQueue.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Hardware: Der Taster schaltet die Versorgung direkt ein und wird zusätzlich
 * über IO16 gelesen. Ausschalten darf die Firmware erst NACH dem Loslassen,
 * sonst hält der gedrückte Taster das Gerät an. Deshalb gibt es zwei Events
 * für „lang“: ButtonLongHeld (nach 2 s, für Ton und Hinweis) und ButtonLong
 * (beim Loslassen, löst das Ausschalten aus).
 */
#pragma once
#include <atomic>
#include <cstdint>

#include "debouncer.hpp"
#include "esp_timer.h"
#include "event_queue.hpp"

namespace yarc {

class MainButton {
public:
    static constexpr uint32_t kLongMs = 2000; ///< ab hier „lang“ (Firmware-Konzept 3.2)

    /**
     * @brief Pin einrichten und die Abtastung (alle 10 ms) starten.
     *
     * Ist der Taster beim Start gedrückt (Einschalten), wird dieser Druck
     * ignoriert, bis er losgelassen ist (heldSinceBoot()).
     * @param queue Ziel für ButtonPressStart/Short/LongHeld/Long
     * Thread: einmal aus app_main. Die Abtastung läuft im esp_timer-Task.
     */
    void start(EventQueue &queue);

    /** @brief Entprellt gedrückt (der Druck vom Einschalten zählt nicht). Thread: beliebig. */
    bool isPressed() const { return pressed_.load(); }

    /** @brief Der Druck vom Einschalten hält noch an. Für „≥ 3 s halten = Bluetooth an“ (Schritt 5). */
    bool heldSinceBoot() const { return heldSinceBoot_.load(); }

    /** @brief Dauer des aktuellen Drucks in ms, 0 = nicht gedrückt. Thread: beliebig. */
    uint32_t heldMs() const;

private:
    static void onTimer(void *self); ///< esp_timer-Callback, ruft sample()
    void sample();                   ///< einen Abtastwert verarbeiten

    EventQueue *queue_ = nullptr;
    esp_timer_handle_t timer_ = nullptr;
    Debouncer debouncer_;
    std::atomic<bool> pressed_{false};       ///< entprellt und nicht ignoriert
    std::atomic<bool> heldSinceBoot_{false}; ///< Druck vom Einschalten läuft noch
    std::atomic<uint32_t> downMs_{0};        ///< Zeitpunkt des Drückens
    bool longSent_ = false;                  ///< ButtonLongHeld für diesen Druck gemeldet
};

} // namespace yarc
