/**
 * @file    sh1106.h
 * @brief   Minimaler Treiber für das 1,3"-OLED mit SH1106 (128 × 64, I²C):
 *          Framebuffer und Grafik-Grundelemente.
 * @layer   drivers (C, ESP-IDF)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Aus der Test-App übernommen (dort auf der Platine Rev 1 geprüft) und um
 * die Drehung um 180° ergänzt. Der Treiber heilt sich selbst: Schlägt eine
 * Übertragung fehl, wird das Display neu initialisiert (siehe sh1106_flush).
 *
 * Thread: Alle Funktionen sind über einen rekursiven Mutex geschützt, die
 * Zeichenfunktionen (pixel, rect …) aber nur, wenn der Aufrufer
 * sh1106_lock() hält. In der Box-Firmware zeichnet nur der Ablauf-Task.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SH1106_WIDTH  128 /**< sichtbare Breite in Pixeln */
#define SH1106_HEIGHT 64  /**< sichtbare Höhe in Pixeln */

/**
 * @brief Display an einem bereits angelegten I²C-Bus initialisieren.
 * @param bus    Handle des I²C-Masters
 * @param addr   7-Bit-Adresse (0x3C oder 0x3D)
 * @param scl_hz Taktfrequenz (Box: 100 kHz für mehr Störabstand)
 * @return ESP_OK oder I²C-Fehler. Nebenwirkung: Display ist danach an und leer.
 */
esp_err_t sh1106_init(i2c_master_bus_handle_t bus, uint8_t addr, uint32_t scl_hz);

/** @brief Framebuffer löschen (wirkt erst mit sh1106_flush). */
void sh1106_clear(void);
/** @brief Framebuffer ganz füllen (on = alle Pixel an). */
void sh1106_fill(bool on);
/** @brief Einzelnes Pixel setzen/löschen. Außerhalb des Bildes: ignoriert. */
void sh1106_pixel(int x, int y, bool on);
/** @brief Waagerechte Linie der Breite w ab (x, y). */
void sh1106_hline(int x, int y, int w, bool on);
/** @brief Senkrechte Linie der Höhe h ab (x, y). */
void sh1106_vline(int x, int y, int h, bool on);
/** @brief Rechteck-Umriss. */
void sh1106_rect(int x, int y, int w, int h, bool on);
/** @brief Gefülltes Rechteck. */
void sh1106_fill_rect(int x, int y, int w, int h, bool on);

/**
 * @brief Framebuffer übertragen.
 *
 * Sendet vorher die Einstellungen neu, die ein gestörtes Byte verstellen kann
 * (Rev 1: Störungen durch den 5-V-Wandler). Schlägt die Übertragung fehl,
 * wird das Display einmal neu initialisiert und das Bild erneut gesendet.
 * @return ESP_OK oder I²C-Fehler. Blockiert ca. 10–40 ms.
 */
esp_err_t sh1106_flush(void);

/** @brief Kontrast/Helligkeit 0–255 (sofort wirksam). */
void sh1106_set_contrast(uint8_t value);
/** @brief Darstellung invertieren (sofort wirksam). */
void sh1106_set_invert(bool invert);
/** @brief Panel ein-/ausschalten. Der Framebuffer bleibt erhalten. */
void sh1106_set_on(bool on);
/** @brief Bild um 180° drehen (Segment-Remap und COM-Scan umkehren). */
void sh1106_set_rotated(bool rotated);

/** @brief Bus zurücksetzen und Display neu initialisieren (Framebuffer bleibt). */
esp_err_t sh1106_reinit(void);

/** @brief Display für mehrere Aufrufe exklusiv belegen (rekursiv). */
void sh1106_lock(void);
/** @brief Gegenstück zu sh1106_lock(). */
void sh1106_unlock(void);

/** @brief Gerät vom Bus abmelden (vor dem Löschen des Busses). */
void sh1106_deinit(void);

/** @brief Anzahl fehlgeschlagener I²C-Übertragungen seit dem Start. */
uint32_t sh1106_error_count(void);

#ifdef __cplusplus
}
#endif
