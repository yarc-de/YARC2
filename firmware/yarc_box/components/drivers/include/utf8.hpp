/**
 * @file    utf8.hpp
 * @brief   Minimaler UTF-8-Decoder für die Textausgabe auf dem Display.
 * @layer   drivers (nur Header, ohne ESP-IDF, auch auf dem Mac nutzbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once
#include <cstddef>
#include <cstdint>

namespace yarc::utf8 {

/** Ersatz für ungültige Bytefolgen (wird als „?“ dargestellt). */
constexpr uint32_t kInvalid = '?';

/**
 * @brief Nächsten Codepoint lesen und den Zeiger weiterschieben.
 *
 * Unterstützt 1- bis 4-Byte-Folgen. Ungültige Folgen ergeben kInvalid und
 * überspringen genau ein Byte, damit die Ausgabe nicht hängen bleibt.
 * @param s Zeiger auf den aktuellen Stand im nullterminierten String
 * @return Codepoint, 0 am Ende des Strings (Zeiger bleibt dann stehen)
 */
inline uint32_t next(const char *&s)
{
    const auto *p = reinterpret_cast<const uint8_t *>(s);
    const uint8_t b0 = p[0];
    if (b0 == 0) return 0;
    int len;
    uint32_t cp;
    if (b0 < 0x80) { s += 1; return b0; }
    else if ((b0 & 0xE0) == 0xC0) { len = 2; cp = b0 & 0x1F; }
    else if ((b0 & 0xF0) == 0xE0) { len = 3; cp = b0 & 0x0F; }
    else if ((b0 & 0xF8) == 0xF0) { len = 4; cp = b0 & 0x07; }
    else { s += 1; return kInvalid; } // Folgebyte ohne Startbyte
    for (int i = 1; i < len; i++) {
        if ((p[i] & 0xC0) != 0x80) { s += 1; return kInvalid; } // Folge abgebrochen
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    s += len;
    return cp;
}

/** @brief Anzahl Codepoints (= Zeichen auf dem Display). */
inline size_t length(const char *s)
{
    size_t n = 0;
    while (next(s)) n++;
    return n;
}

} // namespace yarc::utf8
