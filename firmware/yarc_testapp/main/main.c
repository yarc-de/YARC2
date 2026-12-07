/*
 * YARC 2.0 – Test-App für die Inbetriebnahme der Platine
 *
 * Menü über den BOOT-Taster: kurz = nächster Eintrag, lang = Test starten.
 * Innerhalb eines Tests: lang = zurück ins Menü.
 *
 *   1. Display   2. Servo   3. 5V schalten   4. Piezo   5. Taster / Aus   6. GPS
 */
#include <stdio.h>
#include "power.h"
#include "sh1106.h"
#include "ui.h"
#include "test_display.h"
#include "test_servo.h"
#include "test_5v.h"
#include "test_piezo.h"
#include "test_button.h"
#include "test_gps.h"
#include "power_mgr.h"
#include "esp_log.h"
#include "esp_chip_info.h"
#include "esp_psram.h"
#include "esp_flash.h"

static const char *TAG = "yarc_test";

typedef struct {
    const char *name;
    void (*run)(void);
} test_t;

static const test_t TESTS[] = {
    {"1 Display", test_display_run},
    {"2 Servo", test_servo_run},
    {"3 5V schalten", test_5v_run},
    {"4 Piezo", test_piezo_run},
    {"5 Taster / Aus", test_button_run},
    {"6 GPS", test_gps_run},
};
#define NTESTS (int)(sizeof(TESTS) / sizeof(TESTS[0]))

static void draw_menu(int sel)
{
    char buf[32];
    sh1106_clear();
    int vbus = power_vbus_mv();
    snprintf(buf, sizeof(buf), "YARC  %.2fV %s", power_vsys_mv() / 1000.0, vbus > 4000 ? "USB" : "Akku");
    sh1106_text(0, 0, buf, 1);
    sh1106_hline(0, 9, SH1106_WIDTH, true);
    for (int i = 0; i < NTESTS; i++) {
        int y = 12 + i * 9;
        if (i == sel) sh1106_rect(0, y - 1, SH1106_WIDTH, 9, true);
        sh1106_text(4, y, TESTS[i].name, 1);
    }
    if (NTESTS <= 4) sh1106_text(0, 56, "kurz:weiter lang:Start", 1);
    sh1106_flush();
}

void app_main(void)
{
    power_init(); /* als Erstes: Selbsthaltung übernehmen */
    ui_init();

    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flash = 0;
    esp_flash_get_size(NULL, &flash);
    ESP_LOGI(TAG, "════════════════════════════════════════");
    ESP_LOGI(TAG, " YARC 2.0 Platinentest");
    ESP_LOGI(TAG, " ESP32-S3 Rev %d.%d, %d Kerne, Flash %lu MB, PSRAM %u MB",
             chip.revision / 100, chip.revision % 100, chip.cores,
             (unsigned long)(flash / (1024 * 1024)), (unsigned)(esp_psram_get_size() / (1024 * 1024)));
    ESP_LOGI(TAG, "════════════════════════════════════════");

    ESP_ERROR_CHECK(display_setup());
    power_mgr_start();

    int sel = 0, logged = -1;
    for (;;) {
        if (logged != sel) {
            ESP_LOGI(TAG, "Menü: BOOT kurz = nächster Test, lang = starten  (Auswahl: %s)", TESTS[sel].name);
            logged = sel;
        }
        draw_menu(sel);
        ui_event_t ev = ui_wait(2000); /* alle 2 s Spannung aktualisieren */
        if (ev == UI_SHORT) {
            sel = (sel + 1) % NTESTS;
        } else if (ev == UI_LONG) {
            TESTS[sel].run();
            display_restart(); /* wie ein Reset: I2C und Display komplett neu */
            test_servo_report();
            logged = -1;
        }
    }
}
