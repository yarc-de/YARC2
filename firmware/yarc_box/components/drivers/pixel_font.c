/**
 * @file    pixel_font.c
 * @brief   Suche einer Glyphe in einer Pixelschrift, siehe pixel_font.h.
 * @layer   drivers (C, ohne Hardware)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "pixel_font.h"

const uint8_t *pixel_font_glyph(const pixel_font_t *font, uint32_t cp)
{
    // Binäre Suche in der sortierten Codepoint-Liste (rund 200 Einträge).
    int lo = 0, hi = font->count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const uint32_t c = font->codepoints[mid];
        if (c == cp) return font->bitmaps + mid * font->height;
        if (c < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    // Unbekanntes Zeichen: „?“ (liegt sicher im ASCII-Teil).
    return cp == '?' ? font->bitmaps : pixel_font_glyph(font, '?');
}
