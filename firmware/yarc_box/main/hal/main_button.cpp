/**
 * @file    main_button.cpp
 * @brief   Haupttaster, siehe main_button.hpp.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "main_button.hpp"

#include "board.hpp"
#include "driver/gpio.h"
#include "esp_log.h"

namespace yarc {

namespace {
constexpr const char *TAG = "main_btn";
constexpr uint64_t kSamplePeriodUs = 10 * 1000; // 10 ms Abtastung
bool readPin() { return gpio_get_level(board::kMainButton) == 0; } // aktiv LOW
} // namespace

void MainButton::start(EventQueue &queue)
{
    queue_ = &queue;
    gpio_config_t cfg{};
    cfg.pin_bit_mask = 1ULL << board::kMainButton;
    cfg.mode = GPIO_MODE_INPUT;
    cfg.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&cfg);

    // Druck vom Einschalten erkennen: Er wird erst nach dem Loslassen gültig.
    const bool down = readPin();
    debouncer_ = Debouncer(down);
    heldSinceBoot_ = down;
    downMs_ = nowMs();
    ESP_LOGI(TAG, "Start, Taster %s", down ? "gedrückt (vom Einschalten)" : "offen");

    esp_timer_create_args_t args{};
    args.callback = &MainButton::onTimer;
    args.arg = this;
    args.name = "main_btn";
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer_));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer_, kSamplePeriodUs));
}

uint32_t MainButton::heldMs() const
{
    return (pressed_ || heldSinceBoot_) ? nowMs() - downMs_ : 0;
}

void MainButton::onTimer(void *self)
{
    static_cast<MainButton *>(self)->sample();
}

void MainButton::sample()
{
    const uint32_t now = nowMs();
    if (debouncer_.update(readPin(), now)) {
        if (debouncer_.pressed()) {
            // Neuer Druck
            downMs_ = now;
            longSent_ = false;
            pressed_ = true;
            queue_->post(EventType::ButtonPressStart);
        } else if (heldSinceBoot_) {
            // Druck vom Einschalten beendet: ab jetzt zählen Drücke normal.
            heldSinceBoot_ = false;
        } else {
            pressed_ = false;
            queue_->post(now - downMs_ >= kLongMs ? EventType::ButtonLong : EventType::ButtonShort);
        }
    }
    // Lang gehalten: einmal melden, solange der Taster noch gedrückt ist.
    if (pressed_ && !longSent_ && now - downMs_ >= kLongMs) {
        longSent_ = true;
        queue_->post(EventType::ButtonLongHeld);
    }
}

} // namespace yarc
