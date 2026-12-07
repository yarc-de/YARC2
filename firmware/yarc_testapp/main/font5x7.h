#pragma once
#include <stdint.h>

/**
 * 5x7-Font. Liefert 5 Spaltenbytes (Bit 0 = oberste Zeile) für einen
 * Unicode-Codepoint: ASCII 0x20–0x7E sowie Ä Ö Ü ä ö ü ß °.
 * Unbekannte Zeichen ergeben ein Kästchen.
 */
const uint8_t *font5x7_glyph(uint32_t codepoint);
