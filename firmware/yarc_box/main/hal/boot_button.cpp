/**
 * @file    boot_button.cpp
 * @brief   BOOT-Taster, siehe boot_button.hpp.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "boot_button.hpp"

#include "board.hpp"
#include "driver/gpio.h"

namespace yarc {

namespace {
constexpr uint64_t kSamplePeriodUs = 10 * 1000; // 10 ms Abtastung
bool readPin() { return gpio_get_level(board::kBootButton) == 0; } // aktiv LOW
} // namespace

void BootButton::start(EventQueue &queue)
{
    queue_ = &queue;
    gpio_config_t cfg{};
    cfg.pin_bit_mask = 1ULL << board::kBootButton;
    cfg.mode = GPIO_MODE_INPUT;
    cfg.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&cfg);

    esp_timer_create_args_t args{};
    args.callback = &BootButton::onTimer;
    args.arg = this;
    args.name = "boot_btn";
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer_));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer_, kSamplePeriodUs));
}

void BootButton::onTimer(void *self)
{
    static_cast<BootButton *>(self)->sample();
}

void BootButton::sample()
{
    const uint32_t now = nowMs();
    if (debouncer_.update(readPin(), now)) {
        if (debouncer_.pressed()) {
            downMs_ = now;
            holdSent_ = false;
        } else if (now - downMs_ < kShortMaxMs) {
            queue_->post(EventType::BootShort);
        }
        // Loslassen zwischen 0,8 s und 10 s: bewusst kein Event.
    }
    if (debouncer_.pressed() && !holdSent_ && now - downMs_ >= kHoldMs) {
        holdSent_ = true;
        queue_->post(EventType::BootHold10s);
    }
}

} // namespace yarc
