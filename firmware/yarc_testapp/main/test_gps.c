/*
 * Test 6: GPS-Modul an J5 (NEO-6M o. ä.), UART1: ESP TX IO17 -> GPS RX,
 * GPS TX -> ESP RX IO18, PPS optional an IO10.
 *
 * Sucht die Baudrate (gültige NMEA-Sätze mit Prüfsumme), wertet GGA/RMC/GSA/GSV
 * aus und zeigt Fix, Satelliten, Position, Zeit und Zeit bis zum ersten Fix.
 * BOOT kurz = Seite wechseln (Übersicht / Satelliten / Rohdaten), lang = Menü.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test_gps.h"
#include "board.h"
#include "sh1106.h"
#include "ui.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "gps";

#define GPS_UART   UART_NUM_1
#define RX_BUF     2048
#define MAX_SATS   32

static const int BAUDS[] = {9600, 38400, 4800, 115200, 57600, 19200};
#define NBAUDS (int)(sizeof(BAUDS) / sizeof(BAUDS[0]))

typedef struct { int prn, elev, azim, snr; } sat_t;

typedef struct {
    int baud;
    uint32_t sentences, bad_checksum;
    /* GGA */
    int fix_quality, sats_used;
    float hdop, alt_m;
    double lat, lon;
    bool have_pos;
    /* RMC */
    char time[9], date[9];
    bool rmc_valid;
    float speed_kmh;
    /* GSA */
    int fix_type;            /* 1 = keiner, 2 = 2D, 3 = 3D */
    /* GSV */
    int sats_view;
    sat_t sats[MAX_SATS];
    int nsats, nsats_build;
    /* sonstiges */
    char last_line[84];
    int64_t t_start_ms, t_first_fix_ms;
} gps_t;

static gps_t g;
static volatile uint32_t s_pps_count;
static volatile int64_t s_pps_last_us;
static bool s_uart_init, s_pps_init;

/* ── NMEA ───────────────────────────────────────────────────────────────── */

static bool checksum_ok(const char *line)
{
    if (line[0] != '$') return false;
    const char *star = strchr(line, '*');
    if (!star || strlen(star) < 3) return false;
    uint8_t cs = 0;
    for (const char *p = line + 1; p < star; p++) cs ^= (uint8_t)*p;
    return cs == (uint8_t)strtol(star + 1, NULL, 16);
}

/* Zerlegt die Felder in-place (leere Felder bleiben ""), max. n. */
static int split(char *line, char **f, int n)
{
    char *star = strchr(line, '*');
    if (star) *star = 0;
    int k = 0;
    f[k++] = line;
    for (char *p = line; *p && k < n; p++)
        if (*p == ',') { *p = 0; f[k++] = p + 1; }
    return k;
}

static double nmea_deg(const char *v, const char *hemi)
{
    if (!*v) return 0;
    double x = atof(v);
    int deg = (int)(x / 100);
    double d = deg + (x - deg * 100) / 60.0;
    if (*hemi == 'S' || *hemi == 'W') d = -d;
    return d;
}

static void parse(char *line)
{
    char *f[24];
    int n = split(line, f, 24);
    const char *t = f[0] + 3;          /* Talker (GP/GN/GL) überspringen */
    if (strlen(f[0]) < 6) return;

    if (!strcmp(t, "GGA") && n >= 10) {
        g.fix_quality = atoi(f[6]);
        g.sats_used = atoi(f[7]);
        g.hdop = atof(f[8]);
        g.alt_m = atof(f[9]);
        if (g.fix_quality > 0 && *f[2] && *f[4]) {
            g.lat = nmea_deg(f[2], f[3]);
            g.lon = nmea_deg(f[4], f[5]);
            g.have_pos = true;
            if (!g.t_first_fix_ms) {
                g.t_first_fix_ms = esp_timer_get_time() / 1000;
                ESP_LOGI(TAG, "   ERSTER FIX nach %lld s",
                         (long long)(g.t_first_fix_ms - g.t_start_ms) / 1000);
            }
        }
    } else if (!strcmp(t, "RMC") && n >= 10) {
        if (strlen(f[1]) >= 6)
            snprintf(g.time, sizeof(g.time), "%.2s:%.2s:%.2s", f[1], f[1] + 2, f[1] + 4);
        if (strlen(f[9]) >= 6)
            snprintf(g.date, sizeof(g.date), "%.2s.%.2s.%.2s", f[9], f[9] + 2, f[9] + 4);
        g.rmc_valid = *f[2] == 'A';
        g.speed_kmh = atof(f[7]) * 1.852f;
    } else if (!strcmp(t, "GSA") && n >= 3) {
        g.fix_type = atoi(f[2]);
    } else if (!strcmp(t, "GSV") && n >= 4) {
        int msg = atoi(f[2]), total = atoi(f[1]);
        if (msg == 1) g.nsats_build = 0;
        g.sats_view = atoi(f[3]);
        for (int i = 4; i + 3 < n + 1 && i + 3 <= 19 && g.nsats_build < MAX_SATS; i += 4) {
            if (i >= n || !*f[i]) continue;
            sat_t *s = &g.sats[g.nsats_build++];
            s->prn = atoi(f[i]);
            s->elev = i + 1 < n ? atoi(f[i + 1]) : 0;
            s->azim = i + 2 < n ? atoi(f[i + 2]) : 0;
            s->snr = i + 3 < n ? atoi(f[i + 3]) : 0;
        }
        if (msg == total) g.nsats = g.nsats_build;
    }
}

/* Liest verfügbare Bytes, setzt Zeilen zusammen. Rückgabe: Anzahl gültiger Sätze. */
static int pump(int wait_ms)
{
    static char line[100];
    static int len;
    uint8_t buf[256];
    int ok = 0;
    int r = uart_read_bytes(GPS_UART, buf, sizeof(buf), pdMS_TO_TICKS(wait_ms));
    for (int i = 0; i < r; i++) {
        char c = (char)buf[i];
        if (c == '$') len = 0;
        if (c == '\r' || c == '\n') {
            if (len > 6) {
                line[len] = 0;
                if (checksum_ok(line)) {
                    g.sentences++;
                    ok++;
                    strncpy(g.last_line, line, sizeof(g.last_line) - 1);
                    parse(line);
                } else if (line[0] == '$') {
                    g.bad_checksum++;
                }
            }
            len = 0;
        } else if (len < (int)sizeof(line) - 1) {
            line[len++] = c;
        } else {
            len = 0;
        }
    }
    return ok;
}

/* ── Hardware ───────────────────────────────────────────────────────────── */

static void IRAM_ATTR pps_isr(void *arg)
{
    s_pps_count++;
    s_pps_last_us = esp_timer_get_time();
}

static void hw_init(void)
{
    if (!s_uart_init) {
        uart_config_t c = {
            .baud_rate = 9600, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            .source_clk = UART_SCLK_DEFAULT,
        };
        ESP_ERROR_CHECK(uart_driver_install(GPS_UART, RX_BUF, 0, 0, NULL, 0));
        ESP_ERROR_CHECK(uart_param_config(GPS_UART, &c));
        ESP_ERROR_CHECK(uart_set_pin(GPS_UART, PIN_GPS_TX, PIN_GPS_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
        s_uart_init = true;
    }
    if (!s_pps_init) {
        gpio_config_t p = {
            .pin_bit_mask = 1ULL << PIN_GPS_PPS, .mode = GPIO_MODE_INPUT,
            .pull_down_en = GPIO_PULLDOWN_ENABLE, .intr_type = GPIO_INTR_POSEDGE,
        };
        gpio_config(&p);
        if (gpio_install_isr_service(0) != ESP_OK) { /* evtl. schon installiert */ }
        gpio_isr_handler_add(PIN_GPS_PPS, pps_isr, NULL);
        s_pps_init = true;
    }
}

/* ── Anzeige ────────────────────────────────────────────────────────────── */

static void header(const char *page)
{
    char b[24];
    sh1106_clear();
    snprintf(b, sizeof(b), "Test 6: GPS  %s", page);
    sh1106_text(0, 0, b, 1);
    sh1106_hline(0, 9, SH1106_WIDTH, true);
}

static const char *fix_str(void)
{
    if (g.fix_quality == 0) return "kein Fix";
    if (g.fix_type == 2) return "2D-Fix";
    if (g.fix_type == 3) return "3D-Fix";
    return "Fix";
}

static void page_overview(int64_t now_ms)
{
    char b[40];
    header("1/3");
    int secs = (int)((now_ms - g.t_start_ms) / 1000);
    snprintf(b, sizeof(b), "%s  Sat %d/%d", fix_str(), g.sats_used, g.sats_view);
    sh1106_text(0, 12, b, 1);
    if (g.have_pos) {
        snprintf(b, sizeof(b), "%.6f %c", g.lat < 0 ? -g.lat : g.lat, g.lat < 0 ? 'S' : 'N');
        sh1106_text(0, 21, b, 1);
        snprintf(b, sizeof(b), "%.6f %c", g.lon < 0 ? -g.lon : g.lon, g.lon < 0 ? 'W' : 'E');
        sh1106_text(0, 30, b, 1);
    } else {
        snprintf(b, sizeof(b), "suche ... %d:%02d", secs / 60, secs % 60);
        sh1106_text(0, 21, b, 1);
        sh1106_text(0, 30, "Antenne zum Himmel", 1);
    }
    snprintf(b, sizeof(b), "%s %s UTC", g.time[0] ? g.time : "--:--:--", g.date[0] ? g.date : "");
    sh1106_text(0, 39, b, 1);
    if (g.t_first_fix_ms)
        snprintf(b, sizeof(b), "TTFF %ds HDOP %.1f",
                 (int)((g.t_first_fix_ms - g.t_start_ms) / 1000 % 100000), g.hdop);
    else
        snprintf(b, sizeof(b), "%d Bd  %lu Sätze", g.baud, (unsigned long)g.sentences);
    sh1106_text(0, 48, b, 1);
    bool pps_recent = s_pps_count && esp_timer_get_time() - s_pps_last_us < 1500000;
    snprintf(b, sizeof(b), "PPS %lu%s  Höhe %.0fm", (unsigned long)s_pps_count,
             pps_recent ? "*" : "", g.alt_m);
    sh1106_text(0, 56, b, 1);
    sh1106_flush();
}

static void page_sats(void)
{
    char b[24];
    header("2/3");
    snprintf(b, sizeof(b), "Signal (dB-Hz)  %d Sat", g.nsats);
    sh1106_text(0, 12, b, 1);
    /* Balken: Höhe = SNR (0..50 dB-Hz -> 0..34 px), bis 16 Satelliten */
    int n = g.nsats < 16 ? g.nsats : 16;
    for (int i = 0; i < n; i++) {
        int x = i * 8;
        int h = g.sats[i].snr * 34 / 50;
        if (h > 34) h = 34;
        if (h > 0) sh1106_fill_rect(x + 1, 55 - h, 6, h, true);
        else sh1106_hline(x + 1, 54, 6, true);
    }
    sh1106_hline(0, 56, SH1106_WIDTH, true);
    sh1106_flush();
}

static void page_raw(void)
{
    char b[24];
    header("3/3");
    snprintf(b, sizeof(b), "%d Bd  ok %lu  CRC %lu", g.baud, (unsigned long)g.sentences,
             (unsigned long)g.bad_checksum);
    sh1106_text(0, 12, b, 1);
    /* letzte Zeile in 21-Zeichen-Stücken */
    const char *l = g.last_line;
    for (int y = 22; y <= 56 && *l; y += 9) {
        size_t k = strnlen(l, 21);
        memcpy(b, l, k);
        b[k] = 0;
        sh1106_text(0, y, b, 1);
        l += k;
    }
    sh1106_flush();
}

/* ── Ablauf ─────────────────────────────────────────────────────────────── */

static bool find_baud(void)
{
    for (int round = 0;; round++) {
        for (int i = 0; i < NBAUDS; i++) {
            char b[24];
            header("");
            sh1106_text(0, 14, "Suche GPS-Daten ...", 1);
            snprintf(b, sizeof(b), "Baudrate %d", BAUDS[i]);
            sh1106_text(0, 26, b, 1);
            sh1106_text(0, 38, "J5: 3=RX 4=TX", 1);
            sh1106_text(0, 56, "BOOT lang: Menü", 1);
            sh1106_flush();

            uart_set_baudrate(GPS_UART, BAUDS[i]);
            uart_flush_input(GPS_UART);
            int ok = 0;
            uint32_t bytes = 0;
            int64_t t0 = esp_timer_get_time();
            while (esp_timer_get_time() - t0 < 2500000) {
                size_t avail = 0;
                uart_get_buffered_data_len(GPS_UART, &avail);
                bytes += avail;
                ok += pump(100);
                if (ok >= 2) {
                    g.baud = BAUDS[i];
                    ESP_LOGI(TAG, "   NMEA bei %d Baud gefunden", g.baud);
                    return true;
                }
                if (gpio_get_level(PIN_BOOT_BTN) == 0 && ui_poll() == UI_LONG) return false;
            }
            ESP_LOGI(TAG, "   %6d Baud: %s", BAUDS[i], bytes ? "Daten, aber kein gültiges NMEA" : "keine Daten");
        }
        if (round == 0) {
            ESP_LOGW(TAG, "Kein GPS gefunden. Prüfen: VCC an J5 Pin 1 (3,3 V), GND Pin 2,");
            ESP_LOGW(TAG, "GPS-TX an J5 Pin 4 (IO18), GPS-RX an J5 Pin 3 (IO17). Sonst TX/RX tauschen.");
        }
    }
}

void test_gps_run(void)
{
    hw_init();
    memset(&g, 0, sizeof(g));
    s_pps_count = 0;
    g.t_start_ms = esp_timer_get_time() / 1000;

    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "══ Test 6: GPS an J5 (UART1, ESP-TX IO%d, ESP-RX IO%d, PPS IO%d)",
             PIN_GPS_TX, PIN_GPS_RX, PIN_GPS_PPS);
    if (!find_baud()) return;

    int page = 0;
    int64_t t_draw = 0, t_log = 0;
    for (;;) {
        pump(50);
        int64_t now = esp_timer_get_time() / 1000;
        if (now - t_draw >= 250) {
            t_draw = now;
            if (page == 0) page_overview(now);
            else if (page == 1) page_sats();
            else page_raw();
        }
        if (now - t_log >= 5000) {
            t_log = now;
            int maxsnr = 0;
            for (int i = 0; i < g.nsats; i++) if (g.sats[i].snr > maxsnr) maxsnr = g.sats[i].snr;
            ESP_LOGI(TAG, "   %s  Sat %d/%d  max %d dB-Hz  %s UTC  %s  PPS %lu  Sätze %lu  CRC-Fehler %lu",
                     fix_str(), g.sats_used, g.sats_view, maxsnr, g.time[0] ? g.time : "--",
                     g.have_pos ? "" : "(keine Position)", (unsigned long)s_pps_count,
                     (unsigned long)g.sentences, (unsigned long)g.bad_checksum);
            if (g.have_pos)
                ESP_LOGI(TAG, "   Position %.6f, %.6f  Höhe %.0f m  HDOP %.1f", g.lat, g.lon, g.alt_m, g.hdop);
        }
        if (gpio_get_level(PIN_BOOT_BTN) == 0) {
            ui_event_t ev = ui_poll();
            if (ev == UI_LONG) break;
            if (ev == UI_SHORT) page = (page + 1) % 3;
        }
    }
}
