/**
 * @file    led_ring.cpp
 * @brief   LED-Ring des Haupttasters, siehe led_ring.hpp.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "led_ring.hpp"

#include "board.hpp"
#include "driver/ledc.h"
#include "event_queue.hpp"

namespace yarc {

namespace {
constexpr ledc_mode_t kMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kTimer = LEDC_TIMER_2;
constexpr ledc_channel_t kChannel = LEDC_CHANNEL_2;
constexpr uint32_t kFull = 1u << 10; // 10 Bit
constexpr uint32_t kPeriodMs = 20;
} // namespace

void LedRing::init()
{
    ledc_timer_config_t t{};
    t.speed_mode = kMode;
    t.timer_num = kTimer;
    t.duty_resolution = LEDC_TIMER_10_BIT;
    t.freq_hz = 1000;
    t.clk_cfg = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&t));
    ledc_channel_config_t c{};
    c.gpio_num = board::kButtonLed;
    c.speed_mode = kMode;
    c.channel = kChannel;
    c.timer_sel = kTimer;
    c.duty = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&c));

    esp_timer_create_args_t args{};
    args.callback = &LedRing::onTimer;
    args.arg = this;
    args.name = "led";
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer_));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer_, kPeriodMs * 1000));
}

void LedRing::onTimer(void *self)
{
    auto *l = static_cast<LedRing *>(self);
    const uint32_t t = nowMs();
    int p = 0;
    switch (l->enabled_ ? l->pattern_.load() : LedPattern::Off) {
    case LedPattern::Off: p = 0; break;
    case LedPattern::On: p = 1000; break;
    case LedPattern::Breathe: {
        const int x = static_cast<int>(t % 2000);
        const int lin = x < 1000 ? x : 2000 - x; // 0 … 1000 … 0
        p = lin * lin / 1000;                     // grob gammakorrigiert (wie Test-App)
        break;
    }
    case LedPattern::BlinkFast: p = (t / 250) % 2 ? 0 : 1000; break;
    case LedPattern::BlinkSlow: p = (t / 1000) % 2 ? 0 : 1000; break;
    case LedPattern::BlinkSecond: p = (t % 1000) < 300 ? 1000 : 0; break;
    case LedPattern::DoubleFlash: {
        const uint32_t x = t % 1000; // zwei kurze Blitze, dann Pause
        p = (x < 80 || (x >= 200 && x < 280)) ? 1000 : 0;
        break;
    }
    }
    l->set(p);
}

void LedRing::set(int permille)
{
    const int duty = static_cast<int>(kFull * permille / 1000);
    if (duty == lastDuty_) return;
    lastDuty_ = duty;
    ledc_set_duty(kMode, kChannel, duty);
    ledc_update_duty(kMode, kChannel);
}

} // namespace yarc
