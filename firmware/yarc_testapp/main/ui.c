#include "ui.h"
#include "board.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LONG_MS 800

static bool pressed(void) { return gpio_get_level(PIN_BOOT_BTN) == 0; }

void ui_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << PIN_BOOT_BTN,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&cfg);
}

/* Misst einen laufenden Tastendruck aus (blockiert bis Loslassen bzw. bis "lang"). */
static ui_event_t measure(void)
{
    vTaskDelay(pdMS_TO_TICKS(30)); /* entprellen */
    if (!pressed()) return UI_NONE;
    int64_t t0 = esp_timer_get_time();
    while (pressed()) {
        if (esp_timer_get_time() - t0 >= LONG_MS * 1000LL) return UI_LONG;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return UI_SHORT;
}

ui_event_t ui_poll(void)
{
    return pressed() ? measure() : UI_NONE;
}

ui_event_t ui_wait(int timeout_ms)
{
    /* Noch gedrückt vom vorigen Ereignis: erst loslassen. */
    while (pressed()) vTaskDelay(pdMS_TO_TICKS(10));

    int64_t end = timeout_ms < 0 ? INT64_MAX : esp_timer_get_time() + timeout_ms * 1000LL;
    while (esp_timer_get_time() < end) {
        if (pressed()) {
            ui_event_t ev = measure();
            if (ev != UI_NONE) return ev;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return UI_NONE;
}
