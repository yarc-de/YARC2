/**
 * @file    text_catalog.cpp
 * @brief   Zugriff auf die Display-Texte, siehe text_catalog.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "text_catalog.hpp"

namespace yarc {

const char *TextCatalog::raw(TextId id, Lang lang)
{
    const auto i = static_cast<unsigned>(id);
    const auto l = static_cast<unsigned>(lang);
    if (i >= static_cast<unsigned>(TextId::Count) || l >= static_cast<unsigned>(Lang::Count)) return "?";
    const char *t = kBoxTexts[i][l];
    // Rückfall Englisch: Die Tabelle ist vollständig, aber falls später eine
    // Sprache dazukommt, deren Spalte noch Lücken hat.
    return (t && *t) ? t : kBoxTexts[i][static_cast<unsigned>(Lang::En)];
}

std::string TextCatalog::get(TextId id, Lang lang, std::initializer_list<std::string_view> args)
{
    const std::string_view src = raw(id, lang);
    std::string out;
    out.reserve(src.size() + 8);
    for (size_t i = 0; i < src.size(); i++) {
        // Platzhalter {n} mit einer Ziffer n ersetzen, sofern ein Wert da ist.
        if (src[i] == '{' && i + 2 < src.size() && src[i + 2] == '}' && src[i + 1] >= '0' && src[i + 1] <= '9') {
            const size_t n = src[i + 1] - '0';
            if (n < args.size()) {
                out += *(args.begin() + n);
                i += 2;
                continue;
            }
        }
        out += src[i];
    }
    return out;
}

Lang TextCatalog::nextLang(Lang lang)
{
    const auto next = (static_cast<unsigned>(lang) + 1) % static_cast<unsigned>(Lang::Count);
    return static_cast<Lang>(next);
}

} // namespace yarc
