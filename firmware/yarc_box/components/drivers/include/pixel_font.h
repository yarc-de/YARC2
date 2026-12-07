/**
 * @file    pixel_font.h
 * @brief   Datenformat der Pixelschriften und Suche einer Glyphe.
 * @layer   drivers (C, ohne Hardware)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Die Tabellen erzeugt tools/gen_fonts.py aus den BDF-Quellen in fonts/
 * (pixel_fonts.c). Firmware-Konzept 5.2.
 */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Eine Pixelschrift mit fester Zeichenbreite. */
typedef struct {
    uint8_t width;              /**< Zellbreite = Vorschub in Pixeln */
    uint8_t height;             /**< Zellhöhe in Pixeln = Bytes je Glyphe */
    uint16_t count;             /**< Anzahl Glyphen */
    const uint16_t *codepoints; /**< aufsteigend sortiert */
    const uint8_t *bitmaps;     /**< count × height Bytes, Bit 7 = linkes Pixel */
} pixel_font_t;

/** Große Schrift: Spleen 8×16 (16 Zeichen × 4 Zeilen). */
extern const pixel_font_t font_large;
/** Kleine Schrift: misc-fixed 5×8 (25 Zeichen × 8 Zeilen). */
extern const pixel_font_t font_small;

/**
 * @brief Glyphe zu einem Unicode-Codepoint (binäre Suche).
 * @return `height` Bytes. Unbekannte Zeichen ergeben die Glyphe für „?“.
 */
const uint8_t *pixel_font_glyph(const pixel_font_t *font, uint32_t codepoint);

#ifdef __cplusplus
}
#endif
