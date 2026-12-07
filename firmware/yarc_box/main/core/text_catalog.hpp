/**
 * @file    text_catalog.hpp
 * @brief   Zugriff auf die Display-Texte (box_texts.hpp) mit Platzhaltern.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Welche Sprache gilt (Firmware-Konzept 5.1): Spieltexte in der Sprache des
 * Abenteuers, Systemtexte in der Box-Sprache. Das entscheidet der Aufrufer.
 */
#pragma once
#include <initializer_list>
#include <string>
#include <string_view>

#include "box_texts.hpp"
#include "lang.hpp"

namespace yarc {

class TextCatalog {
public:
    /**
     * @brief Text in einer Sprache, Platzhalter {0}, {1} … ersetzt.
     * @param id   Schlüssel
     * @param lang Sprache. Leerer Text → Englisch als Rückfall (wie in der App)
     * @param args Werte für {0}, {1} … der Reihe nach. Fehlende bleiben stehen.
     * @return UTF-8-Text
     */
    static std::string get(TextId id, Lang lang, std::initializer_list<std::string_view> args = {});

    /** @brief Rohtext ohne Ersetzung (zeigt in die Tabelle, kein Kopieren). */
    static const char *raw(TextId id, Lang lang);

    /** @brief Nächste Sprache in der Reihenfolge de → en → fr → it → es → de. */
    static Lang nextLang(Lang lang);
};

} // namespace yarc
