/**
 * @file    lock_controller.cpp
 * @brief   Schloss der Box, siehe lock_controller.hpp.
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "lock_controller.hpp"

#include "esp_log.h"

namespace yarc {

namespace {
constexpr const char *TAG = "lock";
} // namespace

void LockController::init()
{
    state_ = storage_.loadLockState();
    ESP_LOGI(TAG, "Schloss: %s", state_ < 0 ? "unbekannt" : state_ ? "verriegelt" : "offen");
}

uint16_t LockController::currentUs() const
{
    if (state_ < 0) return 0; // unbekannt: Ziel direkt anfahren
    return state_ ? params_.servoClosedUs : params_.servoOpenUs;
}

bool LockController::open()
{
    MoveResult r = servo_.moveTo(currentUs(), params_.servoOpenUs, false);
    bool ok = r.vsysMinMv >= Servo::kAbortMv;
    if (!ok) {
        // Spannung eingebrochen: Hat der Servo die Endlage erreicht? Nicht
        // messbar, also einmal wiederholen (Firmware-Konzept 4.3).
        ESP_LOGW(TAG, "Öffnen: Spannung eingebrochen (%d mV), zweiter Versuch", r.vsysMinMv);
        r = servo_.moveTo(params_.servoOpenUs, params_.servoOpenUs, false);
    }
    state_ = 0;
    storage_.saveLockState(false);
    return ok;
}

LockResult LockController::close()
{
    if (!power_.canLock()) {
        ESP_LOGW(TAG, "Verriegeln verweigert: Akku %d mV", power_.vsysMv());
        return LockResult::LowBattery;
    }
    const MoveResult r = servo_.moveTo(currentUs(), params_.servoClosedUs, true);
    if (r.aborted) {
        // Halb gefahren: zurück auf „offen“, damit der Besitzer an die Box kommt.
        servo_.moveTo(0, params_.servoOpenUs, false);
        state_ = 0;
        storage_.saveLockState(false);
        return LockResult::Aborted;
    }
    state_ = 1;
    storage_.saveLockState(true);
    return LockResult::Ok;
}

} // namespace yarc
