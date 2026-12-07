/*
 * Test 3: 5-V-Zweig schalten (SERVO_EN, IO13 -> Q7 -> Q6 -> Boost U6)
 *
 * BOOT kurz schaltet die 5 V um, lang = 5 V aus und zurück ins Menü.
 * Kein PWM. Solange die 5 V an sind, wird das Display absichtlich laufend
 * neu beschrieben (alle 100 ms) und die I2C-Fehler werden gezählt – so lässt
 * sich prüfen, ob Abhilfen (z. B. Kondensator an TP5) wirken.
 *
 * Messen: TP9 (+5V) und Eingang des Boost (C13 / Drain Q6) gegen TP6 (GND).
 * Ohne Last entlädt sich +5V nur langsam über R20/R21 (~40 kΩ, 220 µF -> τ ≈ 9 s).
 */
#include "test_5v.h"
#include "board.h"
#include "power.h"
#include "sh1106.h"
#include "ui.h"

#include <stdio.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "test_5v";
static uint32_t s_err0;

static void show(bool on, const char *hint)
{
    char buf[32];
    sh1106_clear();
    sh1106_text(0, 0, "Test 3: 5V schalten", 1);
    sh1106_hline(0, 9, SH1106_WIDTH, true);
    sh1106_text_center(16, on ? "5V EIN" : "5V AUS", 2);
    snprintf(buf, sizeof(buf), "VSYS %.2f V", power_vsys_mv() / 1000.0);
    sh1106_text(0, 38, buf, 1);
    sh1106_text(0, 47, hint, 1);
    sh1106_text(0, 56, "kurz:umsch. lang:Menü", 1);
    sh1106_flush();
}

void test_5v_run(void)
{
    ESP_LOGI(TAG, "════ Test 3: 5 V schalten ════");
    ESP_LOGI(TAG, "BOOT kurz = umschalten, lang = aus + Menü. Messen an TP9 und C13 (Boost-Eingang).");
    bool on = false;
    gpio_set_level(PIN_SERVO_PWM, 0);
    gpio_set_level(PIN_SERVO_EN, 0);
    show(false, "TP9 messen");
    int64_t t_switch = esp_timer_get_time();

    for (;;) {
        /* Bei EIN: Display alle 100 ms beschreiben (Belastungstest), sonst 1 s warten */
        ui_event_t ev = ui_wait(on ? 100 : 1000);
        int secs = (int)((esp_timer_get_time() - t_switch) / 1000000);
        if (ev == UI_LONG) break;
        if (ev == UI_SHORT) {
            on = !on;
            gpio_set_level(PIN_SERVO_EN, on);
            if (on) s_err0 = sh1106_error_count();
            t_switch = esp_timer_get_time();
            ESP_LOGI(TAG, "SERVO_EN (IO13) = %d  -> 5 V %s  (VSYS %d mV)", on, on ? "EIN" : "AUS", power_vsys_mv());
            if (!on) {
                unsigned long n = (unsigned long)(sh1106_error_count() - s_err0);
                ESP_LOGI(TAG, "  I2C-Fehler während 5 V EIN: %lu", n);
                vTaskDelay(pdMS_TO_TICKS(2000)); /* Q6 schaltet langsam ab */
                sh1106_reinit();
                char hint[24];
                snprintf(hint, sizeof(hint), "Fehler bei EIN: %lu", n);
                show(false, hint);
            }
            continue;
        }
        if (on) {
            char hint[24];
            unsigned long n = (unsigned long)(sh1106_error_count() - s_err0);
            snprintf(hint, sizeof(hint), "I2C-Fehler %lu", n);
            show(true, hint);
            static int last_logged = -1;
            if (secs != last_logged) {
                last_logged = secs;
                ESP_LOGI(TAG, "  EIN seit %d s, VSYS %d mV, I2C-Fehler %lu", secs, power_vsys_mv(), n);
            }
            continue;
        }
        ESP_LOGI(TAG, "  AUS seit %d s, VSYS %d mV, IO13=%d", secs, power_vsys_mv(), gpio_get_level(PIN_SERVO_EN));
        {
            char hint[24];
            snprintf(hint, sizeof(hint), "aus seit %d s", secs);
            show(false, hint);
        }
    }
    gpio_set_level(PIN_SERVO_EN, 0);
    ESP_LOGI(TAG, "5 V aus, zurück ins Menü");
    vTaskDelay(pdMS_TO_TICKS(2000));
}
