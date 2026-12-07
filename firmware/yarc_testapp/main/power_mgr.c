/*
 * Abschaltautomatik (Konzept Abschnitt 6), läuft als eigene Task neben Menü
 * und Tests:
 *
 *   - Haupttaster lang (≥ 2 s) und Loslassen  -> Ausschalten (überall)
 *   - keine Bedienung für AUTO_OFF_MS (nur am Akku) -> Ausschalten,
 *     30 s vorher zwei Warntöne; jeder Tastendruck setzt die Zeit zurück
 *   - VSYS < LOWBAT_MV für LOWBAT_S Sekunden am Stück (nur am Akku) -> Ausschalten
 *
 * Ausschalten: Servo aus, Abschaltton, „Aus“, Display aus, POWER_HOLD LOW,
 * ohne USB Deep Sleep ohne Wecker. Mit USB (+JP3) bleibt das Gerät an; nach
 * 3 s wird die Selbsthaltung wieder übernommen.
 */
#include <stdio.h>
#include "power_mgr.h"
#include "power.h"
#include "board.h"
#include "sh1106.h"
#include "test_piezo.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "aus";

#define LONG_PRESS_MS   2000
#define DEBOUNCE_MS     30
#define AUTO_OFF_MS     (5 * 60 * 1000)   /* 5 min ohne Bedienung */
#define WARN_BEFORE_MS  (30 * 1000)
#define LOWBAT_MV       3400
#define LOWBAT_S        10
#define OFF_WAIT_MS     3000
#define ENABLE_POWER_MGR 1   /* 0 = Abschaltautomatik aus (Gegenprobe) */

static volatile int64_t s_last_activity_ms;
static volatile bool s_btn_pressed, s_btn_long;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static bool usb_present(void) { return power_vbus_mv() > 4000; }

void power_mgr_activity(void) { s_last_activity_ms = now_ms(); }
bool power_mgr_button_pressed(void) { return s_btn_pressed; }
bool power_mgr_button_long(void) { return s_btn_long; }

int power_mgr_auto_off_left_s(void)
{
    if (usb_present()) return -1;
    int64_t left = AUTO_OFF_MS - (now_ms() - s_last_activity_ms);
    return left > 0 ? (int)(left / 1000) : 0;
}

void power_mgr_shutdown(const char *reason)
{
    ESP_LOGW(TAG, "Ausschalten (%s): Servo aus, Display aus, POWER_HOLD LOW", reason);
    gpio_set_level(PIN_SERVO_EN, 0);
    gpio_set_level(PIN_SERVO_PWM, 0);
    gpio_set_level(PIN_BTN_LED, 0);
    piezo_beep(3000, 80);
    piezo_beep(2000, 150);

    sh1106_lock();
    sh1106_clear();
    sh1106_text_center(18, "Aus", 2);
    sh1106_text_center(44, reason, 1);
    sh1106_flush();
    vTaskDelay(pdMS_TO_TICKS(600));
    sh1106_clear();
    sh1106_flush();
    sh1106_set_on(false);   /* bleibt aus, auch wenn ein Test weiterzeichnet */
    sh1106_unlock();

    gpio_set_level(PIN_POWER_HOLD, 0);
    if (!usb_present()) {
        /* Deep Sleep ohne Wecker: Der ESP zieht fast nichts, Q4 sperrt über
         * C16/R9 sauber, kein Brownout-Neustart. */
        ESP_LOGW(TAG, "Deep Sleep, Versorgung fällt ab");
        esp_deep_sleep_start();
    }

    /* Mit USB: abwarten, ob die Versorgung abfällt (ohne JP3: ja). */
    vTaskDelay(pdMS_TO_TICKS(OFF_WAIT_MS));
    gpio_set_level(PIN_POWER_HOLD, 1);
    sh1106_set_on(true);
    ESP_LOGW(TAG, "Gerät ist nach %d ms noch an (USB, JP3 hält). POWER_HOLD wieder HIGH.", OFF_WAIT_MS);
    power_mgr_activity();
}

static void task(void *arg)
{
    bool raw_last = gpio_get_level(PIN_MAIN_BTN) == 0, stable = raw_last;
    bool ignore = stable;            /* Druck vom Einschalten: erst loslassen */
    bool warned = false;
    int64_t t_change = now_ms(), t_down = t_change, t_vsys = 0;
    int low_count = 0;

    for (;;) {
        int64_t now = now_ms();

        /* BOOT zählt als Bedienung */
        if (gpio_get_level(PIN_BOOT_BTN) == 0) power_mgr_activity();

        /* Haupttaster entprellen */
        bool raw = gpio_get_level(PIN_MAIN_BTN) == 0;
        if (raw != raw_last) { raw_last = raw; t_change = now; }
        if (raw != stable && now - t_change >= DEBOUNCE_MS) {
            stable = raw;
            power_mgr_activity();
            if (stable) {
                t_down = now;
            } else {
                bool was_long = s_btn_long;
                s_btn_long = false;
                if (ignore) ignore = false;
                else if (was_long) power_mgr_shutdown("Taster");
            }
        }
        s_btn_pressed = stable && !ignore;
        if (s_btn_pressed && !s_btn_long && now - t_down >= LONG_PRESS_MS) {
            s_btn_long = true;
            ESP_LOGI(TAG, "Haupttaster lang – Loslassen schaltet aus");
            piezo_beep(4000, 60);
        }

        /* Zeitüberschreitung und Akku leer: nur am Akku. USB nur alle 500 ms prüfen. */
        static bool usb;
        static int64_t t_usb;
        if (now - t_usb >= 500) { t_usb = now; usb = usb_present(); }
        if (usb) {
            power_mgr_activity();
            warned = false;
            low_count = 0;
        } else {
            int64_t idle = now - s_last_activity_ms;
            if (idle >= AUTO_OFF_MS) {
                power_mgr_shutdown("Zeit");
            } else if (idle >= AUTO_OFF_MS - WARN_BEFORE_MS && !warned) {
                warned = true;
                ESP_LOGW(TAG, "Keine Bedienung: Ausschalten in %d s", WARN_BEFORE_MS / 1000);
                piezo_beep(3000, 100);
                vTaskDelay(pdMS_TO_TICKS(150));
                piezo_beep(3000, 100);
            } else if (idle < AUTO_OFF_MS - WARN_BEFORE_MS) {
                warned = false;
            }

            if (now - t_vsys >= 1000) {
                t_vsys = now;
                int v = power_vsys_mv();
                low_count = v < LOWBAT_MV ? low_count + 1 : 0;
                if (low_count == 1) ESP_LOGW(TAG, "VSYS %d mV < %d mV", v, LOWBAT_MV);
                if (low_count >= LOWBAT_S) power_mgr_shutdown("Akku leer");
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void power_mgr_start(void)
{
    if (!ENABLE_POWER_MGR) { ESP_LOGW(TAG, "Abschaltautomatik AUS (ENABLE_POWER_MGR 0)"); return; }
    gpio_config_t in = {
        .pin_bit_mask = 1ULL << PIN_MAIN_BTN,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&in);
    gpio_config_t led = { .pin_bit_mask = 1ULL << PIN_BTN_LED, .mode = GPIO_MODE_OUTPUT };
    gpio_config(&led);
    gpio_set_level(PIN_BTN_LED, 0);
    power_mgr_activity();
    xTaskCreate(task, "power_mgr", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "Abschaltautomatik: Haupttaster lang = Aus, am Akku nach %d min ohne Bedienung, VSYS < %d mV",
             AUTO_OFF_MS / 60000, LOWBAT_MV);
}
