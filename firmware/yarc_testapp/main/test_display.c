/*
 * Test 1: OLED-Display (SH1106 an I2C, SDA IO8 / SCL IO9)
 *
 * display_setup(): I2C-Bus-Scan (0x3C/0x3D) und Initialisierung – beim Start,
 *                  weil alle Tests das Display brauchen.
 * test_display_run(): Prüfbilder, je ca. 4 s. BOOT kurz = weiter, lang = Menü.
 * Was bei jedem Bild zu prüfen ist, steht in der seriellen Konsole.
 */
#include "test_display.h"
#include "board.h"
#include "power.h"
#include "sh1106.h"
#include "ui.h"

#include <stdio.h>
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "test_display";

#define I2C_FREQ_HZ  100000   /* 100 kHz: mehr Störabstand bei Kabelanschluss (400 kHz ging, aber s. Servo-Test) */
#define STEP_MS      4000

static i2c_master_bus_handle_t s_bus;
static uint8_t s_addr;
static float s_fps;

/* ── Hilfen ─────────────────────────────────────────────────────────────── */

static bool s_abort;

/* Wartet ms Millisekunden; BOOT kurz = sofort weiter, lang = Test abbrechen. */
static void wait_step(int ms)
{
    if (s_abort) return;
    if (ui_wait(ms) == UI_LONG) s_abort = true;
}

/* Für Animationen: prüft den Taster ohne zu warten. true = Schleife beenden. */
static bool poll_skip(void)
{
    ui_event_t ev = ui_poll();
    if (ev == UI_LONG) s_abort = true;
    return ev != UI_NONE || s_abort;
}

static void step(int nr, int total, const char *name, const char *check)
{
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "── Bild %d/%d: %s", nr, total, name);
    ESP_LOGI(TAG, "   Prüfen: %s", check);
}

/* ── I2C ────────────────────────────────────────────────────────────────── */

static esp_err_t bus_init(void)
{
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_I2C_SDA,
        .scl_io_num = PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = false, /* externe 4,7k vorhanden */
    };
    return i2c_new_master_bus(&cfg, &s_bus);
}

/* Scannt den Bus, gibt die erste Display-Adresse zurück (0 = keins gefunden). */
static uint8_t bus_scan(void)
{
    uint8_t found = 0;
    int count = 0;
    ESP_LOGI(TAG, "I2C-Scan (SDA=IO%d, SCL=IO%d) ...", PIN_I2C_SDA, PIN_I2C_SCL);
    for (uint8_t a = 0x08; a < 0x78; a++) {
        if (i2c_master_probe(s_bus, a, 20) == ESP_OK) {
            ESP_LOGI(TAG, "  Gerät auf 0x%02X", a);
            count++;
            if (!found && (a == 0x3C || a == 0x3D)) found = a;
        }
    }
    if (count == 0) ESP_LOGW(TAG, "  kein Gerät gefunden");
    return found;
}

/* ── Prüfbilder ─────────────────────────────────────────────────────────── */

#define TOTAL 9

static void pic_all_on(void)
{
    step(1, TOTAL, "Alle Pixel an", "gleichmäßig hell, keine dunklen Pixel/Zeilen/Spalten");
    sh1106_fill(true);
    sh1106_flush();
    wait_step(STEP_MS);
}

static void pic_all_off(void)
{
    step(2, TOTAL, "Alle Pixel aus", "komplett schwarz, keine hängenden hellen Pixel");
    sh1106_fill(false);
    sh1106_flush();
    wait_step(STEP_MS);
}

static void pic_frame(void)
{
    step(3, TOTAL, "Rahmen",
         "1-px-Rahmen an allen 4 Kanten vollständig sichtbar. Fehlt links/rechts eine Linie: COLUMN_OFFSET in sh1106.c anpassen");
    sh1106_clear();
    sh1106_rect(0, 0, SH1106_WIDTH, SH1106_HEIGHT, true);
    sh1106_rect(2, 2, SH1106_WIDTH - 4, SH1106_HEIGHT - 4, true);
    sh1106_text_center(20, "Rahmen", 1);
    sh1106_text_center(32, "alle 4 Kanten", 1);
    sh1106_text_center(42, "sichtbar?", 1);
    sh1106_flush();
    wait_step(STEP_MS);
}

static void pic_orientation(void)
{
    step(4, TOTAL, "Ausrichtung",
         "Text lesbar, 'OBEN LINKS' oben links. Gespiegelt: 0xA1/0xA0, auf dem Kopf: 0xC8/0xC0 in sh1106.c tauschen");
    sh1106_clear();
    sh1106_text(0, 0, "OBEN LINKS", 1);
    sh1106_text(SH1106_WIDTH - sh1106_text_width("UNTEN RECHTS", 1), 56, "UNTEN RECHTS", 1);
    /* Pfeil nach oben links */
    for (int i = 0; i < 20; i++) sh1106_pixel(14 + i, 12 + i, true);
    sh1106_hline(14, 12, 8, true);
    sh1106_vline(14, 12, 8, true);
    sh1106_flush();
    wait_step(STEP_MS);
}

static void pic_checker(void)
{
    step(5, TOTAL, "Schachbrett + invertiert",
         "feines Muster ohne Streifen/Flimmern, nach 2 s invertiert");
    sh1106_clear();
    for (int y = 0; y < SH1106_HEIGHT; y++)
        for (int x = 0; x < SH1106_WIDTH; x++)
            if (((x / 4) + (y / 4)) & 1) sh1106_pixel(x, y, true);
    sh1106_flush();
    wait_step(STEP_MS / 2);
    sh1106_set_invert(true);
    wait_step(STEP_MS / 2);
    sh1106_set_invert(false);
}

static void pic_font(void)
{
    step(6, TOTAL, "Zeichensatz", "alle Zeichen sauber, Umlaute ÄÖÜäöüß korrekt");
    sh1106_clear();
    sh1106_text(0, 0, "ABCDEFGHIJKLMNOPQRSTU", 1);
    sh1106_text(0, 9, "VWXYZ abcdefghijklmno", 1);
    sh1106_text(0, 18, "pqrstuvwxyz 012345678", 1);
    sh1106_text(0, 27, "9 !\"#$%&'()*+,-./:;<", 1);
    sh1106_text(0, 36, "=>?@[\\]^_`{|}~ °", 1);
    sh1106_text(0, 47, "ÄÖÜ äöü ß  Grüße!", 1);
    sh1106_flush();
    wait_step(STEP_MS);
}

static void pic_big(void)
{
    step(7, TOTAL, "Große Schrift", "'YARC' und '2.0' groß und mittig");
    sh1106_clear();
    sh1106_text_center(4, "YARC", 3);
    sh1106_text_center(34, "2.0", 2);
    sh1106_text_center(55, "Display-Test", 1);
    sh1106_flush();
    wait_step(STEP_MS);
}

static void pic_contrast(void)
{
    step(8, TOTAL, "Kontrast", "Helligkeit ändert sich stufenlos von dunkel nach hell");
    char buf[24];
    for (int v = 0; v <= 255; v += 5) {
        sh1106_clear();
        sh1106_fill_rect(0, 0, SH1106_WIDTH, 40, true);
        snprintf(buf, sizeof(buf), "Kontrast %3d", v);
        sh1106_text_center(46, buf, 1);
        sh1106_rect(0, 56, SH1106_WIDTH, 8, true);
        sh1106_fill_rect(0, 56, (v * SH1106_WIDTH) / 255, 8, true);
        sh1106_set_contrast(v);
        sh1106_flush();
        vTaskDelay(pdMS_TO_TICKS(40));
        if (poll_skip()) break;
    }
    sh1106_set_contrast(0x80);
    wait_step(500);
}

static void pic_animation(void)
{
    step(9, TOTAL, "Animation + Bildrate", "Ball läuft flüssig, keine Bildfehler. Bildrate steht im Log");
    int x = 10, y = 10, dx = 3, dy = 2;
    char buf[24];
    int frames = 0;
    int64_t t0 = esp_timer_get_time();
    int64_t end = t0 + STEP_MS * 1000LL;
    while (esp_timer_get_time() < end && !poll_skip()) {
        sh1106_clear();
        sh1106_rect(0, 0, SH1106_WIDTH, SH1106_HEIGHT, true);
        snprintf(buf, sizeof(buf), "%.1f fps", s_fps);
        sh1106_text(4, 3, buf, 1);
        sh1106_fill_rect(x, y, 8, 8, true);
        sh1106_flush();
        frames++;
        x += dx; y += dy;
        if (x <= 1 || x >= SH1106_WIDTH - 9) dx = -dx;
        if (y <= 1 || y >= SH1106_HEIGHT - 9) dy = -dy;
        s_fps = frames * 1e6f / (float)(esp_timer_get_time() - t0);
    }
    ESP_LOGI(TAG, "   Bildrate: %.1f fps (I2C %d kHz)", s_fps, I2C_FREQ_HZ / 1000);
}

static void pic_summary(void)
{
    char buf[32];
    uint32_t err = sh1106_error_count();
    sh1106_clear();
    sh1106_text_center(0, err ? "DISPLAY: FEHLER" : "DISPLAY OK", 1);
    sh1106_hline(0, 10, SH1106_WIDTH, true);
    snprintf(buf, sizeof(buf), "Adresse   0x%02X", s_addr);
    sh1106_text(0, 14, buf, 1);
    snprintf(buf, sizeof(buf), "I2C       %d kHz", I2C_FREQ_HZ / 1000);
    sh1106_text(0, 24, buf, 1);
    snprintf(buf, sizeof(buf), "Bildrate  %.1f fps", s_fps);
    sh1106_text(0, 34, buf, 1);
    snprintf(buf, sizeof(buf), "I2C-Fehler %lu", (unsigned long)err);
    sh1106_text(0, 44, buf, 1);
    sh1106_text(0, 56, "kurz:nochmal lang:Menü", 1);
    sh1106_flush();

    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "══ Ergebnis: %s  (Adresse 0x%02X, %.1f fps, %lu I2C-Fehler)",
             err ? "FEHLER" : "OK", s_addr, s_fps, (unsigned long)err);
    ESP_LOGI(TAG, "   Sichtprüfung der Bilder 1–9 bitte selbst bewerten. BOOT kurz = neuer Durchlauf, lang = Menü.");

    if (ui_wait(-1) == UI_LONG) s_abort = true;
}

/* ── Einstieg ───────────────────────────────────────────────────────────── */

esp_err_t display_setup(void)
{
    esp_err_t err = bus_init();
    if (err != ESP_OK) return err;

    while ((s_addr = bus_scan()) == 0) {
        ESP_LOGE(TAG, "Kein Display gefunden. Mögliche Ursachen:");
        ESP_LOGE(TAG, "  - Lötbrücken JP1/JP2 passen nicht zur Pinfolge des Moduls (GND/VCC)");
        ESP_LOGE(TAG, "  - Stiftleiste J4 / Modul nicht verlötet, SDA/SCL vertauscht");
        ESP_LOGE(TAG, "  - 3,3 V fehlt (TP5 messen)");
        ESP_LOGE(TAG, "Neuer Versuch in 3 s ...");
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
    ESP_LOGI(TAG, "Display gefunden auf 0x%02X", s_addr);

    err = sh1106_init(s_bus, s_addr, I2C_FREQ_HZ);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Initialisierung fehlgeschlagen: %s", esp_err_to_name(err));
        return err;
    }

    /* Startbild */
    sh1106_clear();
    sh1106_text_center(8, "YARC 2.0", 2);
    sh1106_text_center(30, "Platinentest", 1);
    char buf[32];
    snprintf(buf, sizeof(buf), "Reset: %s", power_reset_reason_str());
    sh1106_text_center(48, buf, 1);
    sh1106_flush();
    vTaskDelay(pdMS_TO_TICKS(1500));
    return ESP_OK;
}

void test_display_run(void)
{
    ESP_LOGI(TAG, "════ Test 1: Display ════");
    s_abort = false;
    void (*const pics[])(void) = {
        pic_all_on, pic_all_off, pic_frame, pic_orientation, pic_checker,
        pic_font, pic_big, pic_contrast, pic_animation, pic_summary,
    };
    while (!s_abort) {
        for (unsigned i = 0; i < sizeof(pics) / sizeof(pics[0]) && !s_abort; i++) pics[i]();
    }
    sh1106_set_invert(false);
    sh1106_set_contrast(0x80);
}

esp_err_t display_restart(void)
{
    sh1106_lock();
    sh1106_deinit();
    if (s_bus) i2c_del_master_bus(s_bus);
    s_bus = NULL;
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 10 && err != ESP_OK; attempt++) {
        if (attempt) {
            vTaskDelay(pdMS_TO_TICKS(100));
            sh1106_deinit();
        }
        if (!s_bus) err = bus_init();
        else err = ESP_OK;
        if (err == ESP_OK) err = sh1106_init(s_bus, s_addr, I2C_FREQ_HZ);
    }
    if (err != ESP_OK) ESP_LOGE(TAG, "Display-Neustart fehlgeschlagen: %s", esp_err_to_name(err));
    sh1106_unlock();
    return err;
}
