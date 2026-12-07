/**
 * @file    servo.cpp
 * @brief   Servo des Schlosses, siehe servo.hpp.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "servo.hpp"

#include <algorithm>

#include "board.hpp"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "event_queue.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "power_hw.hpp"

namespace yarc {

namespace {
constexpr const char *TAG = "servo";
constexpr ledc_mode_t kMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kTimer = LEDC_TIMER_0; // Timer 0/Kanal 0 sind für den Servo reserviert
constexpr ledc_channel_t kChannel = LEDC_CHANNEL_0;
constexpr ledc_timer_bit_t kRes = LEDC_TIMER_14_BIT;
constexpr uint32_t kPeriodUs = 20000; // 50 Hz
constexpr uint32_t kStepMs = 20;      // ein Puls je Schritt
} // namespace

void Servo::init()
{
    ledc_timer_config_t t{};
    t.speed_mode = kMode;
    t.duty_resolution = kRes;
    t.timer_num = kTimer;
    t.freq_hz = 1000000 / kPeriodUs;
    t.clk_cfg = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&t));
    ledc_channel_config_t c{};
    c.gpio_num = board::kServoPwm;
    c.speed_mode = kMode;
    c.channel = kChannel;
    c.timer_sel = kTimer;
    c.duty = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    esp_timer_create_args_t a{};
    a.callback = &Servo::onLivePause;
    a.arg = this;
    a.name = "servo_live";
    ESP_ERROR_CHECK(esp_timer_create(&a, &liveTimer_));
    off();
}

void Servo::startPulses(uint32_t us)
{
    setPulse(us); // ein neues Tastverhältnis gilt erst ab der nächsten Periode: nichts wird abgeschnitten
    if (!pulsing_) {
        // Aus der Pause: Timer neu starten, damit die erste Periode sofort und
        // vollständig beginnt. Nie bei laufenden Pulsen, das würde einen kürzen.
        ledc_timer_rst(kMode, kTimer);
        pulsing_ = true;
    }
}

void Servo::quietPulses()
{
    // Tastverhältnis 0 statt ledc_stop(): ledc_stop() schneidet einen laufenden
    // Puls sofort ab, der Servo sieht dann einen zu kurzen Puls und zuckt
    // (Sprung nach links beim Einstellen, Test 04.12.2026).
    ledc_set_duty(kMode, kChannel, 0);
    ledc_update_duty(kMode, kChannel);
    pulsing_ = false;
}

void Servo::onLivePause(void *self)
{
    auto *s = static_cast<Servo *>(self);
    if (s->live_) s->quietPulses(); // Signal LOW ab Periodenende, 5 V bleiben an
}

void Servo::setPulse(uint32_t us)
{
    const uint32_t duty = us * ((1u << kRes) - 1) / kPeriodUs;
    ledc_set_duty(kMode, kChannel, duty);
    ledc_update_duty(kMode, kChannel);
}

void Servo::off()
{
    // Reihenfolge wichtig: erst das Signal LOW, dann die 5 V weg. Sonst speist
    // IO12 den stromlosen Servo über seinen Signaleingang.
    if (pulsing_) {
        quietPulses();                  // letzten Puls vollständig ausgeben
        vTaskDelay(pdMS_TO_TICKS(25));  // eine Periode (20 ms) abwarten
    }
    ledc_stop(kMode, kChannel, 0);
    gpio_set_level(board::kServoEn, 0);
}

void Servo::beginLive(uint16_t us)
{
    us = std::clamp(us, kMinUs, kMaxUs);
    gpio_set_level(board::kServoEn, 1);
    vTaskDelay(pdMS_TO_TICKS(kSoftStartMs));
    startPulses(us);
    live_ = true;
    esp_timer_stop(liveTimer_);
    esp_timer_start_once(liveTimer_, kLivePulseMs * 1000);
    ESP_LOGI(TAG, "Einstellen: %u µs", us);
}

void Servo::setLive(uint16_t us)
{
    if (!live_) return;
    esp_timer_stop(liveTimer_);
    startPulses(std::clamp(us, kMinUs, kMaxUs)); // nach einer Pause wieder mit vollem Puls
    esp_timer_start_once(liveTimer_, kLivePulseMs * 1000);
}

void Servo::endLive()
{
    if (!live_) return;
    live_ = false;
    esp_timer_stop(liveTimer_);
    vTaskDelay(pdMS_TO_TICKS(kStepMs)); // letzten Puls ausgeben
    off();
    vTaskDelay(pdMS_TO_TICKS(kSettleMs));
    ESP_LOGI(TAG, "Einstellen beendet");
}

MoveResult Servo::moveTo(uint16_t fromUs, uint16_t toUs, bool abortOnLowVoltage)
{
    toUs = std::clamp(toUs, kMinUs, kMaxUs);
    const uint16_t start = fromUs == 0 ? toUs : std::clamp(fromUs, kMinUs, kMaxUs);
    MoveResult r;
    r.vsysBeforeMv = hw_.vsysMv();
    r.vsysMinMv = r.vsysBeforeMv;

    gpio_set_level(board::kServoEn, 1); // 5-V-Boost ein
    if (leadMs_) vTaskDelay(pdMS_TO_TICKS(leadMs_)); // Rev 1: 5 V brauchen ca. 50 ms
    // Erst die Lage halten, in der der Servo schon steht: Er „fängt“ sich, statt
    // beim ersten Puls zu zucken. Dann gleichmäßig losfahren.
    startPulses(start);
    if (holdMs_) vTaskDelay(pdMS_TO_TICKS(holdMs_));

    const uint32_t t0 = nowMs();
    for (;;) {
        const uint32_t elapsed = nowMs() - t0;
        if (elapsed >= moveMs_) break;
        // gleichmäßig von start nach toUs
        setPulse(start + (static_cast<int>(toUs) - start) * static_cast<int>(elapsed) / static_cast<int>(moveMs_));
        const int v = hw_.vsysMv();
        r.vsysMinMv = std::min(r.vsysMinMv, v);
        if (abortOnLowVoltage && v < kAbortMv) {
            r.aborted = true;
            ESP_LOGW(TAG, "VSYS %d mV < %d mV: Bewegung abgebrochen", v, kAbortMv);
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(kStepMs));
    }
    if (!r.aborted) {
        setPulse(toUs);
        vTaskDelay(pdMS_TO_TICKS(kStepMs)); // letzten Puls sicher ausgeben
    }
    off();
    // Rev 1: Q6 sperrt langsam, der Boost läuft kurz nach. Erst danach I²C.
    vTaskDelay(pdMS_TO_TICKS(kSettleMs));
    ESP_LOGI(TAG, "%u → %u µs, VSYS %d → min %d mV%s", start, toUs, r.vsysBeforeMv, r.vsysMinMv,
             r.aborted ? ", ABGEBROCHEN" : "");
    return r;
}

} // namespace yarc
