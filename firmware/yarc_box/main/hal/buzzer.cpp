/**
 * @file    buzzer.cpp
 * @brief   Piezo BZ1, siehe buzzer.hpp.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "buzzer.hpp"

#include <iterator>

#include "board.hpp"
#include "driver/ledc.h"
#include "freertos/task.h"

namespace yarc {

namespace {
constexpr ledc_mode_t kMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kTimer = LEDC_TIMER_1;     // Timer 0 gehört dem Servo
constexpr ledc_channel_t kChannel = LEDC_CHANNEL_1; // Kanal 0 gehört dem Servo
constexpr ledc_timer_bit_t kRes = LEDC_TIMER_10_BIT;
constexpr uint32_t kFullDuty = 1u << 10;

/** Ein Ton einer Folge. hz = 0 = Pause. */
struct Note {
    uint16_t hz;
    uint16_t ms;
};

/** Tonfolgen. Frequenzen um 3–4 kHz, weil der Piezo dort am lautesten ist. */
constexpr Note kClick[] = {{4000, 15}};
constexpr Note kLongPress[] = {{4000, 60}};
constexpr Note kWarning[] = {{3000, 100}, {0, 150}, {3000, 100}};
constexpr Note kPowerOff[] = {{3000, 80}, {2000, 150}};
// Spieltöne: „tief“ heißt hier 2,5 kHz, tiefer wird der Piezo zu leise.
constexpr Note kFar[] = {{2500, 250}};
constexpr Note kNear[] = {{3000, 120}, {0, 40}, {4000, 160}};
constexpr Note kReached[] = {{3000, 100}, {3500, 100}, {4000, 100}, {4500, 220}};
constexpr Note kError[] = {{4000, 120}, {0, 30}, {3200, 120}, {0, 30}, {2500, 220}};
constexpr Note kFanfare[] = {{3000, 120}, {0, 30}, {3000, 120}, {0, 30}, {3000, 120}, {4000, 400},
                             {0, 80}, {3500, 140}, {4500, 600}};
constexpr Note kTick[] = {{4000, 30}};
constexpr Note kLockDone[] = {{3000, 250}, {0, 120}, {3000, 250}};
} // namespace

void Buzzer::init()
{
    ledc_timer_config_t t{};
    t.speed_mode = kMode;
    t.timer_num = kTimer;
    t.duty_resolution = kRes;
    t.freq_hz = 4000;
    t.clk_cfg = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&t));

    ledc_channel_config_t c{};
    c.gpio_num = board::kPiezo;
    c.speed_mode = kMode;
    c.channel = kChannel;
    c.timer_sel = kTimer;
    c.duty = 0; // still
    ESP_ERROR_CHECK(ledc_channel_config(&c));

    queue_ = xQueueCreate(8, sizeof(Sound));
    idle_ = xSemaphoreCreateBinary();
    xSemaphoreGive(idle_);
    xTaskCreate(&Buzzer::taskEntry, "buzzer", 2560, this, 6, nullptr);
}

void Buzzer::play(Sound sound)
{
    if (volume_ == Volume::Off || !queue_) return;
    xQueueSend(queue_, &sound, 0);
}

void Buzzer::stop()
{
    if (!queue_) return;
    xQueueReset(queue_);
    abort_ = true; // laufende Folge bricht nach dem aktuellen Ton ab
}

bool Buzzer::waitIdle(uint32_t timeoutMs)
{
    if (!queue_) return true;
    const TickType_t start = xTaskGetTickCount();
    const TickType_t limit = pdMS_TO_TICKS(timeoutMs);
    // Erst warten, bis die Queue leer ist, dann bis der letzte Ton fertig ist.
    // Differenzen statt Endzeit: bleibt beim Überlauf des Tick-Zählers richtig.
    while (uxQueueMessagesWaiting(queue_) > 0) {
        if (xTaskGetTickCount() - start >= limit) return false;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    const TickType_t used = xTaskGetTickCount() - start;
    if (xSemaphoreTake(idle_, used < limit ? limit - used : 0) != pdTRUE) return false;
    xSemaphoreGive(idle_);
    return true;
}

void Buzzer::taskEntry(void *self)
{
    auto *b = static_cast<Buzzer *>(self);
    Sound s;
    for (;;) {
        if (xQueueReceive(b->queue_, &s, portMAX_DELAY) != pdTRUE) continue;
        xSemaphoreTake(b->idle_, portMAX_DELAY); // „spielt gerade“
        b->abort_ = false;
        b->playNow(s);
        b->silence();
        xSemaphoreGive(b->idle_);
    }
}

void Buzzer::playNow(Sound sound)
{
    const Note *notes = nullptr;
    size_t n = 0;
    switch (sound) {
    case Sound::Click:     notes = kClick;     n = std::size(kClick);     break;
    case Sound::LongPress: notes = kLongPress; n = std::size(kLongPress); break;
    case Sound::Warning:   notes = kWarning;   n = std::size(kWarning);   break;
    case Sound::PowerOff:  notes = kPowerOff;  n = std::size(kPowerOff);  break;
    case Sound::Far:       notes = kFar;       n = std::size(kFar);       break;
    case Sound::Near:      notes = kNear;      n = std::size(kNear);      break;
    case Sound::Reached:   notes = kReached;   n = std::size(kReached);   break;
    case Sound::Error:     notes = kError;     n = std::size(kError);     break;
    case Sound::Fanfare:   notes = kFanfare;   n = std::size(kFanfare);   break;
    case Sound::Tick:      notes = kTick;      n = std::size(kTick);      break;
    case Sound::LockDone:  notes = kLockDone;  n = std::size(kLockDone);  break;
    }
    for (size_t i = 0; i < n && !abort_; i++) tone(notes[i].hz, notes[i].ms);
}

void Buzzer::tone(uint32_t hz, uint32_t ms)
{
    if (hz > 0 && volume_ != Volume::Off) {
        // Tastverhältnis: 50 % = lauteste Einstellung, 8 % deutlich leiser.
        const uint32_t pct = volume_ == Volume::Loud ? 50 : 8;
        ledc_set_freq(kMode, kTimer, hz);
        ledc_set_duty(kMode, kChannel, kFullDuty * pct / 100);
        ledc_update_duty(kMode, kChannel);
    } else {
        silence();
    }
    vTaskDelay(pdMS_TO_TICKS(ms));
}

void Buzzer::silence()
{
    ledc_set_duty(kMode, kChannel, 0);
    ledc_update_duty(kMode, kChannel);
}

} // namespace yarc
