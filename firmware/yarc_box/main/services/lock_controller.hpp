/**
 * @file    lock_controller.hpp
 * @brief   Schloss der Box: Öffnen und Verriegeln mit dem Servo, Akkuprüfung,
 *          Schlossstatus im NVS (Firmware-Konzept 3.4, 4.2, 4.3, 6.3).
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Der Countdown vor dem Verriegeln gehört zum Ablauf (BoxController). Hier
 * nur die Bewegung und ihre Regeln:
 * - Verriegeln wird unter 3,5 V am Akku verweigert und bricht unter 3,2 V ab
 *   (die Box bleibt dann offen, fail-safe für den Besitzer).
 * - Öffnen bricht nie wegen Unterspannung ab, bei einem Einbruch wird es
 *   einmal wiederholt.
 * Thread: nur Ablauf-Task. open()/close() blockieren ca. 1 s (Servo).
 */
#pragma once
#include <cstdint>

#include "params.hpp"
#include "power_manager.hpp"
#include "servo.hpp"
#include "storage.hpp"

namespace yarc {

/** Ergebnis von LockController::close(). */
enum class LockResult : uint8_t {
    Ok,         ///< verriegelt
    LowBattery, ///< verweigert: Akku unter 3,5 V („Erst laden“)
    Aborted,    ///< Spannung beim Fahren unter 3,2 V: abgebrochen, Box offen
};

class LockController {
public:
    LockController(Servo &servo, PowerManager &power, Storage &storage, const Params &params)
        : servo_(servo), power_(power), storage_(storage), params_(params)
    {
    }

    /** @brief Gespeicherten Schlossstatus lesen. Bewegt den Servo nicht (6.3). */
    void init();

    /**
     * @brief Schloss öffnen. Speichert den Status vor der Bewegung nicht als
     *        „offen“, sondern erst danach (bricht der Strom ab, öffnet der
     *        nächste Versuch erneut).
     * @return true, wenn die Bewegung ohne Spannungseinbruch durchlief (sonst nach Wiederholung)
     */
    bool open();

    /** @brief Schloss verriegeln (nach dem Countdown). */
    LockResult close();

    /** @brief Zuletzt bekannter Status: verriegelt. */
    bool isLocked() const { return state_ == 1; }

    /** @brief Status bekannt (der Servo wurde schon einmal bewegt). */
    bool known() const { return state_ >= 0; }

private:
    /** Startpuls für die nächste Bewegung (0 = unbekannt). */
    uint16_t currentUs() const;

    Servo &servo_;
    PowerManager &power_;
    Storage &storage_;
    const Params &params_;
    int state_ = -1; ///< -1 unbekannt, 0 offen, 1 verriegelt
};

} // namespace yarc
