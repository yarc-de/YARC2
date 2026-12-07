#include "sh1106.h"
#include "font5x7.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <string.h>

/* SH1106 hat 132 RAM-Spalten, das sichtbare Panel beginnt bei Spalte 2.
 * Ist das Bild seitlich verschoben (Rahmen-Test!), hier anpassen. */
#define COLUMN_OFFSET 2
#define I2C_TIMEOUT_MS 100
#define PAGES (SH1106_HEIGHT / 8)

static const char *TAG = "sh1106";
static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_dev;
static uint8_t s_fb[PAGES][SH1106_WIDTH];
static uint32_t s_errors;
static SemaphoreHandle_t s_mtx;

/* Menü/Tests und die Abschalt-Task greifen auf das Display zu. */
void sh1106_lock(void)
{
    if (!s_mtx) s_mtx = xSemaphoreCreateRecursiveMutex();
    xSemaphoreTakeRecursive(s_mtx, portMAX_DELAY);
}
void sh1106_unlock(void) { xSemaphoreGiveRecursive(s_mtx); }

static esp_err_t send_cmds(const uint8_t *cmds, size_t n)
{
    uint8_t buf[32];
    if (!s_dev) return ESP_ERR_INVALID_STATE;
    if (n > sizeof(buf) - 1) return ESP_ERR_INVALID_SIZE;
    buf[0] = 0x00; /* Control-Byte: Folge von Kommandos */
    memcpy(&buf[1], cmds, n);
    esp_err_t err = i2c_master_transmit(s_dev, buf, n + 1, I2C_TIMEOUT_MS);
    if (err != ESP_OK) {
        s_errors++;
        ESP_LOGE(TAG, "Kommando 0x%02X fehlgeschlagen: %s", cmds[0], esp_err_to_name(err));
    }
    return err;
}

/* SH1106 kennt nur Page-Addressing (keine SSD1306-Befehle 0x20/0x21/0x22!).
 * Bild gespiegelt oder auf dem Kopf: 0xA1<->0xA0 bzw. 0xC8<->0xC0 tauschen. */
static const uint8_t init_cmds[] = {
    0xAE,       /* Display aus */
    0xEE,       /* Read-Modify-Write beenden (falls durch Störung aktiviert) */
    0x32,       /* Ladungspumpe 8,0 V (Reset-Wert) */
    0xB0,       /* Page 0 */
    0x00, 0x10, /* Spalte 0 */
    0xD5, 0x80, /* Taktteiler */
    0xA8, 0x3F, /* Multiplex 64 */
    0xD3, 0x00, /* Display-Offset */
    0x40,       /* Startzeile 0 */
    0xAD, 0x8B, /* DC-DC an */
    0xA1,       /* Segment-Remap */
    0xC8,       /* COM-Scan invertiert */
    0xDA, 0x12, /* COM-Pins */
    0x81, 0x80, /* Kontrast */
    0xD9, 0x1F, /* Precharge */
    0xDB, 0x40, /* VCOM */
    0xA4,       /* RAM-Inhalt anzeigen */
    0xA6,       /* nicht invertiert */
};

static esp_err_t sh1106_flush_impl(void);

static esp_err_t sh1106_init_impl(i2c_master_bus_handle_t bus, uint8_t addr, uint32_t scl_hz)
{
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = scl_hz,
    };
    s_bus = bus;
    esp_err_t err = i2c_master_bus_add_device(bus, &dev_cfg, &s_dev);
    if (err != ESP_OK) return err;

    err = send_cmds(init_cmds, sizeof(init_cmds));
    if (err != ESP_OK) return err;

    sh1106_clear();
    err = sh1106_flush_impl();
    if (err != ESP_OK) return err;
    return send_cmds((const uint8_t[]){0xAF}, 1); /* Display ein */
}

void sh1106_clear(void) { memset(s_fb, 0, sizeof(s_fb)); }
void sh1106_fill(bool on) { memset(s_fb, on ? 0xFF : 0x00, sizeof(s_fb)); }

void sh1106_pixel(int x, int y, bool on)
{
    if (x < 0 || x >= SH1106_WIDTH || y < 0 || y >= SH1106_HEIGHT) return;
    if (on) s_fb[y / 8][x] |= (1u << (y & 7));
    else    s_fb[y / 8][x] &= ~(1u << (y & 7));
}

void sh1106_hline(int x, int y, int w, bool on) { for (int i = 0; i < w; i++) sh1106_pixel(x + i, y, on); }
void sh1106_vline(int x, int y, int h, bool on) { for (int i = 0; i < h; i++) sh1106_pixel(x, y + i, on); }

void sh1106_rect(int x, int y, int w, int h, bool on)
{
    sh1106_hline(x, y, w, on);
    sh1106_hline(x, y + h - 1, w, on);
    sh1106_vline(x, y, h, on);
    sh1106_vline(x + w - 1, y, h, on);
}

void sh1106_fill_rect(int x, int y, int w, int h, bool on)
{
    for (int j = 0; j < h; j++) sh1106_hline(x, y + j, w, on);
}

/* Nächsten UTF-8-Codepoint lesen (nur 1- und 2-Byte-Folgen nötig). */
static uint32_t next_cp(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s;
    uint32_t cp = *p++;
    if ((cp & 0xE0) == 0xC0 && (*p & 0xC0) == 0x80) {
        cp = ((cp & 0x1F) << 6) | (*p++ & 0x3F);
    } else if (cp >= 0x80) {
        while ((*p & 0xC0) == 0x80) p++; /* längere Folgen überspringen */
        cp = '?';
    }
    *s = (const char *)p;
    return cp;
}

int sh1106_text(int x, int y, const char *s, int scale)
{
    if (scale < 1) scale = 1;
    while (*s) {
        const uint8_t *g = font5x7_glyph(next_cp(&s));
        for (int col = 0; col < 5; col++) {
            for (int row = 0; row < 7; row++) {
                if (g[col] & (1u << row)) {
                    sh1106_fill_rect(x + col * scale, y + row * scale, scale, scale, true);
                }
            }
        }
        x += 6 * scale;
    }
    return x;
}

int sh1106_text_width(const char *s, int scale)
{
    int n = 0;
    while (*s) { next_cp(&s); n++; }
    return n * 6 * scale - scale; /* letzter Zwischenraum zählt nicht */
}

void sh1106_text_center(int y, const char *s, int scale)
{
    sh1106_text((SH1106_WIDTH - sh1106_text_width(s, scale)) / 2, y, s, scale);
}

static esp_err_t flush_raw(void);
static bool s_in_recovery;
static uint8_t s_contrast = 0x80;
static bool s_invert, s_on = true;

/* Vor jedem Bild die Einstellungen neu senden, die ein einzelnes gestörtes
 * Byte auf I2C unbemerkt verstellen kann (Display aus, Kontrast, Spiegelung,
 * Invertierung). Bewusst NICHT 0xAD (DC-DC) und 0xD5 (Takt): die lassen das
 * Panel bei laufendem Display kurz dunkel werden. */
static esp_err_t resync(void)
{
    const uint8_t c[] = {
        0xEE, 0x40, 0xA1, 0xC8, 0x81, s_contrast, 0xA4,
        s_invert ? 0xA7 : 0xA6, s_on ? 0xAF : 0xAE,
    };
    return send_cmds(c, sizeof(c));
}

/* Überträgt den Framebuffer. Schlägt das fehl (Display nach Störung im
 * Reset-Zustand oder Bus hängt), wird das Display einmal neu initialisiert
 * und das Bild erneut gesendet – jede spätere Bildausgabe heilt sich so selbst. */
static esp_err_t sh1106_flush_impl(void)
{
    esp_err_t err = s_in_recovery ? ESP_OK : resync();
    if (err == ESP_OK) err = flush_raw();
    if (err != ESP_OK && !s_in_recovery) {
        s_in_recovery = true;
        i2c_master_bus_reset(s_bus);
        err = send_cmds(init_cmds, sizeof(init_cmds));
        if (err == ESP_OK) err = flush_raw();
        if (err == ESP_OK) err = resync();
        if (err == ESP_OK) ESP_LOGW(TAG, "Display nach Störung wiederhergestellt");
        s_in_recovery = false;
    }
    return err;
}

static esp_err_t flush_raw(void)
{
    if (!s_dev) return ESP_ERR_INVALID_STATE;
    esp_err_t result = ESP_OK;
    for (int page = 0; page < PAGES; page++) {
        const uint8_t addr[] = {
            0xB0 | page,
            0x00 | (COLUMN_OFFSET & 0x0F),
            0x10 | (COLUMN_OFFSET >> 4),
        };
        esp_err_t err = send_cmds(addr, sizeof(addr));
        if (err == ESP_OK) {
            uint8_t buf[1 + SH1106_WIDTH];
            buf[0] = 0x40; /* Control-Byte: Daten */
            memcpy(&buf[1], s_fb[page], SH1106_WIDTH);
            err = i2c_master_transmit(s_dev, buf, sizeof(buf), I2C_TIMEOUT_MS);
            if (err != ESP_OK) {
                s_errors++;
                ESP_LOGE(TAG, "Daten Seite %d fehlgeschlagen: %s", page, esp_err_to_name(err));
            }
        }
        if (err != ESP_OK) result = err;
    }
    if (result != ESP_OK) i2c_master_bus_reset(s_bus); /* hängenden Bus freigeben */
    return result;
}

void sh1106_set_contrast(uint8_t v) { sh1106_lock(); s_contrast = v; send_cmds((const uint8_t[]){0x81, v}, 2); sh1106_unlock(); }
void sh1106_set_invert(bool inv) { sh1106_lock(); s_invert = inv; send_cmds((const uint8_t[]){inv ? 0xA7 : 0xA6}, 1); sh1106_unlock(); }
void sh1106_set_on(bool on) { sh1106_lock(); s_on = on; send_cmds((const uint8_t[]){on ? 0xAF : 0xAE}, 1); sh1106_unlock(); }
static esp_err_t sh1106_reinit_impl(void)
{
    /* Nach Störungen (Spannungseinbruch, EMV) kann der Controller seine
     * Einstellungen verloren haben oder der Bus hängen: Bus zurücksetzen,
     * Init-Folge erneut senden, Bildinhalt neu übertragen. */
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 10 && err != ESP_OK; attempt++) {
        if (attempt) vTaskDelay(pdMS_TO_TICKS(100));
        i2c_master_bus_reset(s_bus);
        err = send_cmds(init_cmds, sizeof(init_cmds));
        if (err == ESP_OK) err = flush_raw();
        if (err == ESP_OK) err = resync();
    }
    return err;
}

static void sh1106_deinit_impl(void)
{
    if (s_dev) i2c_master_bus_rm_device(s_dev);
    s_dev = NULL;
    s_bus = NULL;
}

esp_err_t sh1106_init(i2c_master_bus_handle_t bus, uint8_t addr, uint32_t scl_hz)
{ sh1106_lock(); esp_err_t e = sh1106_init_impl(bus, addr, scl_hz); sh1106_unlock(); return e; }
esp_err_t sh1106_flush(void) { sh1106_lock(); esp_err_t e = sh1106_flush_impl(); sh1106_unlock(); return e; }
esp_err_t sh1106_reinit(void) { sh1106_lock(); esp_err_t e = sh1106_reinit_impl(); sh1106_unlock(); return e; }
void sh1106_deinit(void) { sh1106_lock(); sh1106_deinit_impl(); sh1106_unlock(); }

uint32_t sh1106_error_count(void) { return s_errors; }
