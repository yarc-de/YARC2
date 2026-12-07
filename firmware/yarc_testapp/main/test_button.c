/*
 * Test 5: Haupttaster, LED-Ring, Ausschalten über POWER_HOLD.
 *
 *   Haupttaster (J3, Erkennung IO16, aktiv LOW): Drücke werden gezählt und
 *   ausgemessen. Lang (≥ 2 s) und Loslassen = Ausschalten wie im Gerät
 *   (Konzept Abschnitt 6/9): Servo aus, Display aus, POWER_HOLD LOW.
 *   Bleibt das Gerät an (JP3 + USB hält, oder Taster noch gedrückt),
 *   übernimmt die Firmware die Selbsthaltung nach 3 s wieder und meldet das.
 *
 *   BOOT kurz = LED-Ring-Modus wechseln, BOOT lang = Menü.
 */
#include <stdio.h>
#include "test_button.h"
#include "test_piezo.h"
#include "power_mgr.h"
#include "board.h"
#include "power.h"
#include "sh1106.h"
#include "ui.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "taster";

#define LONG_PRESS_MS   2000

#define LED_MODE_LEDC   LEDC_LOW_SPEED_MODE
#define LED_TMR         LEDC_TIMER_2
#define LED_CH          LEDC_CHANNEL_2
#define LED_FULL        (1u << 10)

typedef enum { LED_OFF, LED_ON, LED_FOLLOW, LED_BLINK, LED_BREATHE, LED_NMODES } led_mode_t;
static const char *LED_NAMES[] = {"aus", "an", "folgt Taster", "blinkt", "atmet"};

static bool s_led_init;

static void led_init(void)
{
    if (s_led_init) return;
    ledc_timer_config_t t = {
        .speed_mode = LED_MODE_LEDC, .timer_num = LED_TMR,
        .duty_resolution = LEDC_TIMER_10_BIT, .freq_hz = 1000, .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&t));
    ledc_channel_config_t c = {
        .gpio_num = PIN_BTN_LED, .speed_mode = LED_MODE_LEDC, .channel = LED_CH,
        .timer_sel = LED_TMR, .duty = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    s_led_init = true;
}

static void led_set(int permille)
{
    ledc_set_duty(LED_MODE_LEDC, LED_CH, LED_FULL * permille / 1000);
    ledc_update_duty(LED_MODE_LEDC, LED_CH);
}

static void led_update(led_mode_t m, bool pressed, int64_t now_ms)
{
    switch (m) {
    case LED_OFF:     led_set(0); break;
    case LED_ON:      led_set(1000); break;
    case LED_FOLLOW:  led_set(pressed ? 1000 : 0); break;
    case LED_BLINK:   led_set((now_ms / 500) % 2 ? 1000 : 0); break;
    case LED_BREATHE: {
        int p = (int)(now_ms % 2000);
        int lin = p < 1000 ? p : 2000 - p;      /* 0..1000..0 */
        led_set(lin * lin / 1000);              /* grob gammakorrigiert */
        break;
    }
    default: break;
    }
}

static void show(led_mode_t m, bool pressed, int count, int last_ms, int held_ms, const char *msg)
{
    char b[24];
    sh1106_clear();
    sh1106_text(0, 0, "Test 5: Taster", 1);
    sh1106_hline(0, 9, SH1106_WIDTH, true);
    snprintf(b, sizeof(b), "Taster: %s", pressed ? "GEDRÜCKT" : "los");
    sh1106_text(0, 12, b, 1);
    if (pressed && held_ms > 0) {
        /* Fortschritt bis zum langen Druck */
        int w = held_ms >= LONG_PRESS_MS ? SH1106_WIDTH : held_ms * SH1106_WIDTH / LONG_PRESS_MS;
        sh1106_rect(0, 21, SH1106_WIDTH, 5, true);
        sh1106_fill_rect(0, 21, w, 5, true);
    } else {
        snprintf(b, sizeof(b), "Drücke %d  zuletzt %d ms", count, last_ms);
        sh1106_text(0, 21, b, 1);
    }
    snprintf(b, sizeof(b), "LED: %s", LED_NAMES[m]);
    sh1106_text(0, 30, b, 1);
    int vbus = power_vbus_mv();
    snprintf(b, sizeof(b), "%.2fV %s  %s", power_vsys_mv() / 1000.0, vbus > 4000 ? "USB" : "Akku",
             power_reset_reason_str());
    sh1106_text(0, 39, b, 1);
    sh1106_text(0, 48, msg ? msg : "lang 2s = Ausschalten", 1);
    sh1106_text(0, 56, "BOOT kurz:LED lang:Menü", 1);
    sh1106_flush();
}

void test_button_run(void)
{
    led_init();

    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "══ Test 5: Haupttaster (IO%d), LED-Ring (IO%d), Ausschalten (IO%d)",
             PIN_MAIN_BTN, PIN_BTN_LED, PIN_POWER_HOLD);
    ESP_LOGI(TAG, "   Haupttaster: kurz = zählen, lang 2 s + loslassen = Ausschalten");
    ESP_LOGI(TAG, "   BOOT kurz = LED-Modus, BOOT lang = Menü");
    ESP_LOGI(TAG, "   Reset-Grund: %s", power_reset_reason_str());

    led_mode_t mode = LED_FOLLOW;
    bool was = power_mgr_button_pressed();
    int64_t t_down = esp_timer_get_time() / 1000, t_draw = 0;
    int count = 0, last_ms = 0;

    /* Erkennung, langer Druck und Ausschalten übernimmt power_mgr (läuft
     * auch im Menü); der Test zeigt nur an und zählt. */
    for (;;) {
        int64_t now = esp_timer_get_time() / 1000;
        bool pressed = power_mgr_button_pressed();
        if (pressed && !was) {
            t_down = now;
            piezo_beep(4000, 15);
        } else if (!pressed && was) {
            int dur = (int)(now - t_down);
            if (dur < LONG_PRESS_MS) {
                count++;
                last_ms = dur;
                ESP_LOGI(TAG, "   Druck %d: %d ms", count, dur);
            }
        }
        was = pressed;

        led_update(mode, pressed, now);

        if (now - t_draw >= 100) {
            t_draw = now;
            int held = pressed ? (int)(now - t_down) : 0;
            const char *m = power_mgr_button_long() ? "Loslassen = Aus" : NULL;
            show(mode, pressed, count, last_ms, held, m);
        }

        /* BOOT nur abfragen, wenn gedrückt (ui_poll misst den Druck blockierend aus). */
        if (gpio_get_level(PIN_BOOT_BTN) == 0) {
            ui_event_t ev = ui_poll();
            if (ev == UI_LONG) break;
            if (ev == UI_SHORT) {
                mode = (mode + 1) % LED_NMODES;
                ESP_LOGI(TAG, "   LED-Modus: %s", LED_NAMES[mode]);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    led_set(0);
}
