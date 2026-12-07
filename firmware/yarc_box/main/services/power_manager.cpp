/**
 * @file    power_manager.cpp
 * @brief   Abschaltautomatik und Akku-Zustand, siehe power_manager.hpp.
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "power_manager.hpp"

#include "esp_log.h"
#include "event_queue.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace yarc {

namespace {
constexpr const char *TAG = "power";
constexpr uint32_t kUsbCheckMs = 500;  // USB-Erkennung: zweimal je Sekunde reicht
constexpr uint32_t kMeasureMs = 1000;  // VSYS: einmal je Sekunde
constexpr int kAvgWeight = 4;          // gleitender Mittelwert über ca. 4 Messungen

const char *toString(ShutdownReason r)
{
    switch (r) {
    case ShutdownReason::Button:       return "Taster";
    case ShutdownReason::Timeout:      return "Zeit";
    case ShutdownReason::BatteryEmpty: return "Akku leer";
    case ShutdownReason::StepDone:     return "Wegpunkt erreicht";
    }
    return "?";
}
} // namespace

const char *toString(BatteryLevel l)
{
    switch (l) {
    case BatteryLevel::Usb:    return "USB";
    case BatteryLevel::Normal: return "Akku ok";
    case BatteryLevel::Low:    return "Akku schwach";
    case BatteryLevel::NoLock: return "Akku niedrig";
    case BatteryLevel::Empty:  return "Akku leer";
    }
    return "?";
}

void PowerManager::begin(uint16_t autoOffS)
{
    autoOffMs_ = autoOffS * 1000u;
    const uint32_t now = nowMs();
    lastActivityMs_ = lastUsbCheckMs_ = lastMeasureMs_ = now;
    usb_ = hw_.usbPresent();
    vsysAvgMv_ = hw_.vsysMv(); // Mittelwert mit der ersten Messung füllen
    level_ = usb_ ? BatteryLevel::Usb : BatteryLevel::Normal;
    if (!usb_) level_ = levelFor(vsysAvgMv_);
    ESP_LOGI(TAG, "Start: %s, VSYS %d mV, Auto-Aus %u s", toString(level_), vsysAvgMv_, autoOffS);
}

void PowerManager::activity()
{
    lastActivityMs_ = nowMs();
    warned_ = false;
}

BatteryLevel PowerManager::levelFor(int mv) const
{
    // Hysterese: Abwärts sofort bei Unterschreiten der Schwelle, aufwärts erst
    // 50 mV darüber. Verhindert Flattern zwischen zwei Stufen.
    auto above = [&](int threshold, BatteryLevel worse) {
        const int up = (level_ >= worse) ? threshold + kHysteresisMv : threshold;
        return mv >= up;
    };
    if (!above(kEmptyMv, BatteryLevel::Empty)) return BatteryLevel::Empty;
    if (!above(kNoLockMv, BatteryLevel::NoLock)) return BatteryLevel::NoLock;
    if (!above(kLowMv, BatteryLevel::Low)) return BatteryLevel::Low;
    return BatteryLevel::Normal;
}

void PowerManager::measure()
{
    const int mv = hw_.vsysMv();
    vsysAvgMv_ += (mv - vsysAvgMv_) / kAvgWeight;
    if (usb_) {
        level_ = BatteryLevel::Usb;
        emptyCount_ = 0;
        return;
    }
    if (level_ == BatteryLevel::Usb) level_ = BatteryLevel::Normal; // gerade abgesteckt
    const BatteryLevel next = levelFor(vsysAvgMv_);
    if (next != level_) ESP_LOGI(TAG, "Akku: %s (%d mV)", toString(next), vsysAvgMv_);
    level_ = next;
    emptyCount_ = level_ == BatteryLevel::Empty ? emptyCount_ + 1 : 0;
}

PowerAction PowerManager::tick(uint32_t now)
{
    if (now - lastUsbCheckMs_ >= kUsbCheckMs) {
        lastUsbCheckMs_ = now;
        const bool usb = hw_.usbPresent();
        if (usb != usb_) {
            ESP_LOGI(TAG, "USB %s", usb ? "angesteckt" : "abgesteckt");
            if (!usb) vsysAvgMv_ = hw_.vsysMv(); // Mittel neu starten: am USB stand VBUS drin
        }
        usb_ = usb;
    }
    if (now - lastMeasureMs_ >= kMeasureMs) {
        lastMeasureMs_ = now;
        measure();
    }

    // Am USB und während eines Updates kein Auto-Aus: Zeit läuft nicht.
    if (usb_ || otaActive_) {
        lastActivityMs_ = now;
        warned_ = false;
        return PowerAction::None;
    }

    if (emptyCount_ >= kEmptySeconds) {
        reason_ = ShutdownReason::BatteryEmpty;
        return PowerAction::Shutdown;
    }

    // Vorzeichenbehaftet rechnen: Ein Tick, der vor der letzten Bedienung
    // eingereiht wurde, trägt eine ältere Zeit als lastActivityMs_. Als
    // uint32_t ergäbe die Differenz ~4 Mrd. ms und damit sofort „Auto-Aus“.
    const int32_t diff = static_cast<int32_t>(now - lastActivityMs_);
    const uint32_t idle = diff > 0 ? static_cast<uint32_t>(diff) : 0;
    if (idle >= autoOffMs_) {
        reason_ = ShutdownReason::Timeout;
        return PowerAction::Shutdown;
    }
    if (!warned_ && autoOffMs_ > kWarnBeforeMs && idle >= autoOffMs_ - kWarnBeforeMs) {
        warned_ = true;
        return PowerAction::WarnAutoOff;
    }
    return PowerAction::None;
}

int PowerManager::secondsUntilAutoOff() const
{
    if (usb_ || otaActive_) return -1;
    const uint32_t idle = nowMs() - lastActivityMs_;
    return idle >= autoOffMs_ ? 0 : static_cast<int>((autoOffMs_ - idle + 999) / 1000);
}

void PowerManager::shutdown(ShutdownReason reason)
{
    ESP_LOGW(TAG, "Ausschalten (%s): POWER_HOLD LOW", toString(reason));
    hw_.hold(false);
    if (!hw_.usbPresent()) hw_.deepSleepUntilButton(); // kehrt nicht zurück

    // Mit USB: abwarten, ob die Versorgung abfällt. Ohne JP3 fällt sie ab,
    // mit JP3 hält USB das Gerät, dann Selbsthaltung wieder übernehmen.
    vTaskDelay(pdMS_TO_TICKS(kUsbHoldWaitMs));
    hw_.hold(true);
    ESP_LOGW(TAG, "Nach %u ms noch an (USB über JP3). POWER_HOLD wieder HIGH.",
             static_cast<unsigned>(kUsbHoldWaitMs));
    activity();
}

} // namespace yarc
