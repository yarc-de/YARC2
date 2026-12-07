/*
 * Test 4: Piezo BZ1 (Murata PKMCS0909E4000, Resonanz 4 kHz) an IO14 über N-FET.
 *
 * Rechtecksignal per LEDC (eigener Timer/Kanal, der Servo nutzt Timer 0/Kanal 0).
 * BOOT kurz = nächstes Signal (bzw. wiederholen), lang = zurück ins Menü.
 */
#include <stdio.h>
#include "test_piezo.h"
#include "board.h"
#include "sh1106.h"
#include "ui.h"
#include "driver/ledc.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "piezo";

#define PZ_MODE  LEDC_LOW_SPEED_MODE
#define PZ_TMR   LEDC_TIMER_1
#define PZ_CH    LEDC_CHANNEL_1
#define PZ_RES   LEDC_TIMER_10_BIT
#define PZ_FULL  (1u << 10)

static bool s_init;

static void pz_init(void)
{
    if (s_init) return;
    ledc_timer_config_t t = {
        .speed_mode = PZ_MODE, .timer_num = PZ_TMR, .duty_resolution = PZ_RES,
        .freq_hz = 4000, .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&t));
    ledc_channel_config_t c = {
        .gpio_num = PIN_PIEZO, .speed_mode = PZ_MODE, .channel = PZ_CH,
        .timer_sel = PZ_TMR, .duty = 0, .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    s_init = true;
}

/* duty_pct: 50 = lauteste Einstellung (symmetrisches Rechteck) */
static void tone_on(int hz, int duty_pct)
{
    ledc_set_freq(PZ_MODE, PZ_TMR, hz);
    ledc_set_duty(PZ_MODE, PZ_CH, PZ_FULL * duty_pct / 100);
    ledc_update_duty(PZ_MODE, PZ_CH);
}

static void tone_off(void)
{
    ledc_set_duty(PZ_MODE, PZ_CH, 0);
    ledc_update_duty(PZ_MODE, PZ_CH);
}

static void tone(int hz, int ms)
{
    if (hz > 0) tone_on(hz, 50);
    vTaskDelay(pdMS_TO_TICKS(ms));
    tone_off();
}

void piezo_beep(int hz, int ms)
{
    pz_init();
    tone(hz, ms);
}

static void show(int idx, int n, const char *name, const char *info)
{
    char buf[24];
    sh1106_clear();
    sh1106_text(0, 0, "Test 4: Piezo", 1);
    sh1106_hline(0, 9, SH1106_WIDTH, true);
    snprintf(buf, sizeof(buf), "Signal %d/%d", idx + 1, n);
    sh1106_text(0, 13, buf, 1);
    sh1106_text(0, 24, name, 1);
    if (info) sh1106_text(0, 34, info, 1);
    sh1106_text(0, 56, "kurz:weiter lang:Menü", 1);
    sh1106_flush();
}

/* ── Signale ────────────────────────────────────────────────────────────── */

static void sig_resonance(void)  { tone(4000, 1000); }

static void sig_sweep(void)
{
    /* 500 Hz -> 8 kHz in 3 s: wo ist es am lautesten? */
    for (int hz = 500; hz <= 8000; hz += 50) {
        tone_on(hz, 50);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    tone_off();
}

static void sig_freqs(void)
{
    static const int F[] = {1000, 2000, 3000, 4000, 5000, 6000};
    for (int i = 0; i < 6; i++) {
        ESP_LOGI(TAG, "   %d Hz", F[i]);
        tone(F[i], 400);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

static void sig_volume(void)
{
    /* Lautstärke über das Tastverhältnis bei 4 kHz */
    static const int D[] = {50, 25, 10, 5, 2};
    for (int i = 0; i < 5; i++) {
        ESP_LOGI(TAG, "   Tastverhältnis %d %%", D[i]);
        tone_on(4000, D[i]);
        vTaskDelay(pdMS_TO_TICKS(500));
        tone_off();
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

static void sig_beeps(void)
{
    /* Bedienrückmeldungen, wie sie im Gerät vorkommen könnten */
    ESP_LOGI(TAG, "   Tastenklick");
    tone(4000, 15);
    vTaskDelay(pdMS_TO_TICKS(700));
    ESP_LOGI(TAG, "   Piep");
    tone(4000, 100);
    vTaskDelay(pdMS_TO_TICKS(700));
    ESP_LOGI(TAG, "   Doppelpiep");
    tone(4000, 80); vTaskDelay(pdMS_TO_TICKS(80)); tone(4000, 80);
    vTaskDelay(pdMS_TO_TICKS(700));
    ESP_LOGI(TAG, "   Erfolg (aufsteigend)");
    tone(2637, 100); tone(3136, 100); tone(4186, 200);
    vTaskDelay(pdMS_TO_TICKS(700));
    ESP_LOGI(TAG, "   Fehler (absteigend)");
    tone(3000, 150); tone(2000, 300);
}

static void sig_alarm(void)
{
    /* Sirene: 3 -> 4,5 kHz auf und ab, 2 s */
    for (int r = 0; r < 4; r++) {
        for (int hz = 3000; hz <= 4500; hz += 50) { tone_on(hz, 50); vTaskDelay(pdMS_TO_TICKS(8)); }
        for (int hz = 4500; hz >= 3000; hz -= 50) { tone_on(hz, 50); vTaskDelay(pdMS_TO_TICKS(8)); }
    }
    tone_off();
}

static void sig_melody(void)
{
    /* Tonleiter C7 -> C8 (2,1–4,2 kHz, im lauten Bereich des Piezos) */
    static const int N[] = {2093, 2349, 2637, 2794, 3136, 3520, 3951, 4186};
    for (int i = 0; i < 8; i++) tone(N[i], 180);
    vTaskDelay(pdMS_TO_TICKS(300));
    for (int i = 7; i >= 0; i--) tone(N[i], 120);
}

typedef struct {
    const char *name;
    const char *info;
    void (*play)(void);
} signal_t;

static const signal_t SIGNALS[] = {
    {"4 kHz, 1 s",          "Resonanz: am lautesten", sig_resonance},
    {"Sweep 0,5-8 kHz",     "wo am lautesten?",       sig_sweep},
    {"1-6 kHz in Stufen",   "1,2,3,4,5,6 kHz",        sig_freqs},
    {"Lautstärke 4 kHz",    "50/25/10/5/2 %",         sig_volume},
    {"Bedientöne",          "Klick,Piep,2x,OK,Fehler", sig_beeps},
    {"Sirene",              "3-4,5 kHz",              sig_alarm},
    {"Tonleiter",           "C7 - C8",                sig_melody},
};
#define N_SIGNALS (int)(sizeof(SIGNALS) / sizeof(SIGNALS[0]))

void test_piezo_run(void)
{
    pz_init();
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "══ Test 4: Piezo (IO14). BOOT kurz = nächstes Signal, lang = Menü");
    for (int i = 0;; i = (i + 1) % N_SIGNALS) {
        const signal_t *s = &SIGNALS[i];
        show(i, N_SIGNALS, s->name, s->info);
        ESP_LOGI(TAG, "── Signal %d/%d: %s (%s)", i + 1, N_SIGNALS, s->name, s->info);
        s->play();
        tone_off();
        if (ui_wait(-1) == UI_LONG) break;
    }
    tone_off();
    gpio_set_level(PIN_PIEZO, 0);
}
