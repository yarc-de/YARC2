/*
 * Minimaler Treiber für das 1,3"-OLED mit SH1106 (128 x 64, I2C).
 * Übernommen aus dem Vorgänger (Projekte/ESP/workspace/blink_server) und erweitert:
 * freie y-Position für Text, Skalierung, UTF-8-Umlaute, Kontrast, Invertieren.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "driver/i2c_master.h"

#define SH1106_WIDTH  128
#define SH1106_HEIGHT 64

/** Display an einem bereits angelegten I2C-Bus initialisieren. */
esp_err_t sh1106_init(i2c_master_bus_handle_t bus, uint8_t addr, uint32_t scl_hz);

void sh1106_clear(void);
void sh1106_fill(bool on);
void sh1106_pixel(int x, int y, bool on);
void sh1106_hline(int x, int y, int w, bool on);
void sh1106_vline(int x, int y, int h, bool on);
void sh1106_rect(int x, int y, int w, int h, bool on);
void sh1106_fill_rect(int x, int y, int w, int h, bool on);

/** Text (UTF-8) an Pixelposition zeichnen, scale 1 = 6 x 8 px je Zeichen. Gibt das Ende in x zurück. */
int sh1106_text(int x, int y, const char *utf8, int scale);
/** Text horizontal zentriert. */
void sh1106_text_center(int y, const char *utf8, int scale);
/** Breite eines Texts in Pixeln. */
int sh1106_text_width(const char *utf8, int scale);

/** Framebuffer übertragen. */
esp_err_t sh1106_flush(void);

void sh1106_set_contrast(uint8_t value);
void sh1106_set_invert(bool invert);
void sh1106_set_on(bool on);

/** Bus zurücksetzen und Display neu initialisieren (Framebuffer bleibt erhalten). */
esp_err_t sh1106_reinit(void);

/** Display für mehrere Aufrufe exklusiv belegen (rekursiv). */
void sh1106_lock(void);
void sh1106_unlock(void);

/** Gerät vom Bus abmelden (vor dem Löschen des Busses). */
void sh1106_deinit(void);

/** Anzahl fehlgeschlagener I2C-Übertragungen seit dem Start. */
uint32_t sh1106_error_count(void);
