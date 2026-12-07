/*
 * Test 2: Servo (MG90S an J2: braun GND, rot +5 V, orange Signal)
 *
 * Ablauf je Bewegung nach Konzept Abschnitt 9 („Servo bewegen“):
 *   1. SERVO_EN (IO13) HIGH -> 5-V-Boost an, 20 ms Softstart abwarten
 *   2. PWM 50 Hz an IO12
 *   3. höchstens 0,6 s bewegen, dabei VSYS überwachen (< 3,2 V -> Abbruch)
 *   4. PWM stoppen, IO12 LOW, dann SERVO_EN LOW
 *
 * Prüfbewegungen: Mitte, links, rechts, Mitte, Schwenk. BOOT kurz = nächste
 * Bewegung, lang = Menü. Danach Handbetrieb: kurz = Position weiterschalten.
 */
#include "test_servo.h"
#include "board.h"
#include "power.h"
#include "sh1106.h"
#include "ui.h"

#include <stdio.h>
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "test_servo";

#define LEDC_MODE      LEDC_LOW_SPEED_MODE
#define LEDC_CH        LEDC_CHANNEL_0
#define LEDC_TMR       LEDC_TIMER_0
#define LEDC_RES       LEDC_TIMER_14_BIT
#define PERIOD_US      20000            /* 50 Hz */

#define PULSE_MIN_US   1000             /* sicherer Bereich für den Test; */
#define PULSE_MID_US   1500             /* MG90S kann ca. 500–2500 µs, */
#define PULSE_MAX_US   2000             /* Endlagen später am Schloss kalibrieren */
#define PULSE_FULL_MIN 600              /* fast voller Weg, mit etwas Abstand */
#define PULSE_FULL_MAX 2400             /* zum Anschlag (Blockierstrom!) */
#define MOVE_MS        600              /* maximale Bewegungsdauer */
#define SOFTSTART_MS   20
#define VSYS_ABORT_MV  3200

typedef struct {
    int pulse_us;
    int vsys_before;
    int vsys_min;
    bool aborted;
} move_result_t;

static bool s_ready;
static int s_pos_us = PULSE_MID_US;

/* Messwerte merken: Die USB-Konsole fällt bei der Störung oft aus. Nach dem
 * Wieder-Einstecken (der Akku hält den ESP am Laufen) gibt das Menü sie erneut aus. */
#define NREPORT 4
static char s_report[NREPORT][96];
static int s_nreport;

static char *report_slot(void)
{
    if (s_nreport >= NREPORT) s_nreport = NREPORT - 1;
    return s_report[s_nreport++];
}

static void report_log(void) { ESP_LOGI(TAG, "   %s", s_report[s_nreport - 1]); }

void test_servo_report(void)
{
    if (!s_nreport) return;
    ESP_LOGI(TAG, "Messwerte letzter Servo-Test:");
    for (int i = 0; i < s_nreport; i++) ESP_LOGI(TAG, "   %s", s_report[i]);
}

static void pwm_init(void)
{
    if (s_ready) return;
    ledc_timer_config_t t = {
        .speed_mode = LEDC_MODE,
        .duty_resolution = LEDC_RES,
        .timer_num = LEDC_TMR,
        .freq_hz = 1000000 / PERIOD_US,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&t));
    ledc_channel_config_t c = {
        .gpio_num = PIN_SERVO_PWM,
        .speed_mode = LEDC_MODE,
        .channel = LEDC_CH,
        .timer_sel = LEDC_TMR,
        .duty = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    ledc_stop(LEDC_MODE, LEDC_CH, 0);
    s_ready = true;
}

static void pwm_set(int pulse_us)
{
    uint32_t duty = (uint32_t)pulse_us * ((1u << LEDC_RES) - 1) / PERIOD_US;
    ledc_set_duty(LEDC_MODE, LEDC_CH, duty);
    ledc_update_duty(LEDC_MODE, LEDC_CH);
}

/* Servo spannungslos und Signal LOW – Reihenfolge wichtig (keine Rückspeisung über IO12). */
/* Versuch: 5 V zwischen den Bewegungen eingeschaltet lassen. Damit lässt sich
 * prüfen, ob das Ein-/Ausschalten (langsame Gate-RC an Q6: ein ~47 ms, aus
 * ~0,5 s) die Störung auslöst oder der Motorstrom selbst. */
static bool s_keep_5v;
#define SETTLE_MS 400

static void servo_off(void)
{
    ledc_stop(LEDC_MODE, LEDC_CH, 0);
    if (!s_keep_5v) gpio_set_level(PIN_SERVO_EN, 0);
}

static void servo_power_off(void)
{
    s_keep_5v = false;
    servo_off();
}

/*
 * Eine Bewegung: from_us -> to_us. Bei from != to wird linear über die Dauer
 * geschwenkt, sonst direkt angefahren.
 */
static move_result_t servo_move(int from_us, int to_us, int duration_ms)
{
    move_result_t r = { .pulse_us = to_us, .vsys_before = power_vsys_mv() };
    r.vsys_min = r.vsys_before;
    if (duration_ms > MOVE_MS) duration_ms = MOVE_MS;

    if (!s_keep_5v) {
        ESP_LOGI(TAG, "   5 V ein (VSYS %d mV)", r.vsys_before);
        gpio_set_level(PIN_SERVO_EN, 1);
        vTaskDelay(pdMS_TO_TICKS(SOFTSTART_MS));
    }
    ESP_LOGI(TAG, "   PWM ein (VSYS %d mV)", power_vsys_mv());

    int64_t t0 = esp_timer_get_time();
    for (;;) {
        int elapsed = (int)((esp_timer_get_time() - t0) / 1000);
        if (elapsed >= duration_ms) break;
        pwm_set(from_us + (to_us - from_us) * elapsed / duration_ms);
        int v = power_vsys_mv();
        ESP_LOGI(TAG, "     t=%3d ms  VSYS %d mV", elapsed, v);
        if (v < r.vsys_min) r.vsys_min = v;
        if (v < VSYS_ABORT_MV) {
            r.aborted = true;
            ESP_LOGW(TAG, "   VSYS %d mV < %d mV: Bewegung abgebrochen", v, VSYS_ABORT_MV);
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    pwm_set(to_us);
    if (!r.aborted) vTaskDelay(pdMS_TO_TICKS(20)); /* letzten Puls sicher ausgeben */
    servo_off();
    s_pos_us = to_us;

    /* Warten, bis Q6 sicher sperrt und der Boost steht (47k x 4,7 uF ~ 0,22 s),
     * erst dann wieder auf den I2C-Bus. Die nächste Bildausgabe sendet alle
     * Einstellungen neu (sh1106_flush -> resync) und heilt das Display. */
    vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));
    return r;
}

/* ── Anzeige ────────────────────────────────────────────────────────────── */

static void show(const char *title, const char *line, const move_result_t *r, const char *hint)
{
    char buf[32];
    sh1106_clear();
    sh1106_text(0, 0, "Test 2: Servo", 1);
    sh1106_hline(0, 9, SH1106_WIDTH, true);
    sh1106_text(0, 12, title, 1);
    if (line) sh1106_text(0, 21, line, 1);

    /* Balken 500–2500 µs, Markierungen bei 1000/1500/2000 */
    int x = 4 + (s_pos_us - 500) * (SH1106_WIDTH - 8) / 2000;
    sh1106_rect(0, 31, SH1106_WIDTH, 9, true);
    for (int us = 1000; us <= 2000; us += 500) sh1106_vline(4 + (us - 500) * (SH1106_WIDTH - 8) / 2000, 40, 2, true);
    sh1106_fill_rect(x - 2, 33, 5, 5, true);

    if (r) {
        snprintf(buf, sizeof(buf), "VSYS %.2f > min %.2f V", r->vsys_before / 1000.0, r->vsys_min / 1000.0);
        sh1106_text(0, 45, buf, 1);
    } else {
        snprintf(buf, sizeof(buf), "VSYS %.2f V", power_vsys_mv() / 1000.0);
        sh1106_text(0, 45, buf, 1);
    }
    if (hint) sh1106_text(0, 56, hint, 1);
    sh1106_flush();
}

static void log_move(const char *name, const move_result_t *r)
{
    ESP_LOGI(TAG, "   %s: %d µs, VSYS %d mV -> min %d mV (Einbruch %d mV)%s", name, r->pulse_us,
             r->vsys_before, r->vsys_min, r->vsys_before - r->vsys_min, r->aborted ? "  ABBRUCH" : "");
}

/* ── Ablauf ─────────────────────────────────────────────────────────────── */

typedef struct {
    const char *name;
    const char *check;
    int from_us, to_us, ms;
} step_t;

static const step_t STEPS[] = {
    {"Mitte 1500us",     "Servo fährt in die Mitte (erster Start: evtl. Sprung)", -1,           PULSE_MID_US, MOVE_MS},
    {"Links 1000us",     "dreht ca. 45° in eine Richtung",                         -1,           PULSE_MIN_US, MOVE_MS},
    {"Rechts 2000us",    "dreht ca. 90° in die andere Richtung",                   -1,           PULSE_MAX_US, MOVE_MS},
    {"Mitte 1500us",     "zurück in die Mitte",                                    -1,           PULSE_MID_US, MOVE_MS},
    {"Schwenk 1000-2000","gleichmäßige Bewegung ohne Ruckeln",                     PULSE_MIN_US, PULSE_MAX_US, MOVE_MS},
    {"Mitte 1500us",     "zurück in die Mitte; danach stromlos, kein Brummen",     -1,           PULSE_MID_US, MOVE_MS},
    {"Voll links 600us", "dreht ca. 80° zur Endlage, ohne Anschlag zu brummen",   -1,           PULSE_FULL_MIN, MOVE_MS},
    {"Voll rechts 2400", "ganzer Weg (~160°) in einem Zug: Display/USB beobachten",-1,          PULSE_FULL_MAX, MOVE_MS},
    {"Voll links 600us", "ganzer Weg zurück",                                     -1,           PULSE_FULL_MIN, MOVE_MS},
    {"Mitte 1500us",     "zurück in die Mitte",                                    -1,           PULSE_MID_US, MOVE_MS},
};
#define NSTEPS (int)(sizeof(STEPS) / sizeof(STEPS[0]))

static const int MANUAL_POS[] = {PULSE_FULL_MIN, PULSE_FULL_MAX, PULSE_FULL_MIN, PULSE_MID_US, 1000, 2000};
#define NMANUAL (int)(sizeof(MANUAL_POS) / sizeof(MANUAL_POS[0]))

void test_servo_run(void)
{
    ESP_LOGI(TAG, "════ Test 2: Servo ════");
    pwm_init();
    servo_power_off();

    show("Bereit", "Servo an J2?", NULL, "kurz:Start lang:Menü");
    ESP_LOGI(TAG, "Servo an J2 anschließen (braun Pin 1 = GND). BOOT kurz = Start.");
    if (ui_wait(-1) == UI_LONG) return;

    s_nreport = 0;
    /* Diagnose: nur 5-V-Boost einschalten, ohne PWM. Läuft das Display dabei
     * weiter, stört erst die Servobewegung; geht es aus, schon der Boost. */
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "── Diagnose: 5 V ein, KEIN PWM, 3 s");
    /* Schnellmessung: VSYS in den ersten ~100 ms nach dem Einschalten so oft
     * wie möglich lesen, um den Einbruch durch den Einschaltstrom zu sehen. */
    int v0 = power_vsys_mv(), vmin = v0, tmin = 0;
    int64_t ts = esp_timer_get_time();
    gpio_set_level(PIN_SERVO_EN, 1);
    while (esp_timer_get_time() - ts < 100000) {
        int v = power_vsys_mv();
        if (v < vmin) { vmin = v; tmin = (int)((esp_timer_get_time() - ts) / 1000); }
    }
    uint32_t err0 = sh1106_error_count();
    snprintf(report_slot(), 96, "5V ein: VSYS %d -> min %d mV nach %d ms (Einbruch %d mV)", v0, vmin, tmin, v0 - vmin);
    report_log();
    for (int t = 0; t <= 3000; t += 200) {
        char b[24];
        int v = power_vsys_mv();
        snprintf(b, sizeof(b), "nur 5V  noch %d s", (3000 - t) / 1000);
        show("Diagnose", b, NULL, NULL);
        ESP_LOGI(TAG, "   t=%4d ms  VSYS %d mV  I2C-Fehler %lu", t, v, (unsigned long)sh1106_error_count());
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    /* 5 V wieder aus: jede Bewegung schaltet sie selbst ein und aus,
     * damit während der Display-Ausgaben kein Boost läuft. */
    gpio_set_level(PIN_SERVO_EN, 0);
    vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));
    int diag_err = (int)(sh1106_error_count() - err0);
    esp_err_t rec = sh1106_reinit();
    snprintf(report_slot(), 96, "Display nach 5V ein: %d I2C-Fehler, danach %s",
             diag_err, rec == ESP_OK ? "wieder da" : "NICHT ansprechbar");
    report_log();
    ESP_LOGI(TAG, "   5 V aus. BOOT kurz = Servo-Bewegungen (5 V je Bewegung ein/aus)");
    show("Diagnose fertig", "Display wieder da?", NULL, "kurz:Servo lang:Menü");
    if (ui_wait(-1) == UI_LONG) { servo_power_off(); return; }

    int worst_drop = 0, aborts = 0;
    for (int i = 0; i < NSTEPS; i++) {
        const step_t *s = &STEPS[i];
        char line[24];
        snprintf(line, sizeof(line), "Schritt %d/%d", i + 1, NSTEPS);
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "── Bewegung %d/%d: %s", i + 1, NSTEPS, s->name);
        ESP_LOGI(TAG, "   Prüfen: %s", s->check);
        if (s->from_us >= 0) {
            /* Schwenk: erst ohne Messung an den Startpunkt */
            servo_move(s_pos_us, s->from_us, MOVE_MS);
            vTaskDelay(pdMS_TO_TICKS(300));
        }
        move_result_t r = servo_move(s->from_us >= 0 ? s->from_us : s_pos_us, s->to_us, s->ms);
        log_move(s->name, &r);
        if (i == 0) {
            snprintf(report_slot(), 96, "1. Bewegung: VSYS %d -> min %d mV, Display-Fehler gesamt %lu",
                     r.vsys_before, r.vsys_min, (unsigned long)sh1106_error_count());
            report_log();
        }
        if (r.vsys_before - r.vsys_min > worst_drop) worst_drop = r.vsys_before - r.vsys_min;
        if (r.aborted) aborts++;
        show(s->name, line, &r, "kurz:weiter lang:Menü");
        if (ui_wait(2500) == UI_LONG) { servo_power_off(); return; }
    }

    char buf[32];
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "══ Ergebnis: größter VSYS-Einbruch %d mV, %d Abbrüche", worst_drop, aborts);
    ESP_LOGI(TAG, "   Weiter im Handbetrieb: BOOT kurz = nächste Position, lang = Menü");
    snprintf(buf, sizeof(buf), "Einbruch max %d mV", worst_drop);
    show(aborts ? "FEHLER: Abbruch" : "Ablauf fertig", buf, NULL, "kurz:Hand lang:Menü");
    if (ui_wait(-1) == UI_LONG) { servo_power_off(); return; }

    /* Handbetrieb */
    for (int i = 0;; i = (i + 1) % NMANUAL) {
        move_result_t r = servo_move(s_pos_us, MANUAL_POS[i], MOVE_MS);
        snprintf(buf, sizeof(buf), "%d us", MANUAL_POS[i]);
        log_move("Hand", &r);
        show("Handbetrieb", buf, &r, "kurz:weiter lang:Menü");
        if (ui_wait(-1) == UI_LONG) break;
    }
    servo_power_off();
}
