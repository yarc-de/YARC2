/**
 * @file    charset.hpp
 * @brief   Zeichenvorrat der Box-Schriften (gleich wie tools/gen_fonts.py, CHARSET).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once
#include <cstdint>
#include <string_view>

#include "utf8.hpp"

namespace yarc {

/** @brief Kann die Box dieses Zeichen darstellen? ASCII, Latin-1, Œ œ €. */
inline bool boxCanShow(uint32_t cp)
{
    return (cp >= 0x20 && cp <= 0x7E) || (cp >= 0xA0 && cp <= 0xFF) || cp == 0x0152 || cp == 0x0153 ||
           cp == 0x20AC;
}

/**
 * @brief Prüft einen UTF-8-Text gegen den Zeichenvorrat.
 * @param allowNewline Zeilenumbruch '\n' erlaubt (Nachrichten)
 */
inline bool boxCanShowText(std::string_view s, bool allowNewline)
{
    const std::string tmp(s); // utf8::next braucht ein Nullbyte am Ende
    const char *p = tmp.c_str();
    while (const uint32_t cp = utf8::next(p)) {
        if (cp == '\n' && allowNewline) continue;
        if (cp == utf8::kInvalid && *(p - 1) != '?') return false; // kaputte UTF-8-Folge
        if (!boxCanShow(cp)) return false;
    }
    // Nullbytes mitten im Text gelten als ungültig
    return tmp.size() == std::char_traits<char>::length(tmp.c_str());
}

} // namespace yarc
