/**
 * @file    game_texts.cpp
 * @brief   Display-Zeilen zu Spielstand und Auswertung, siehe game_texts.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "game_texts.hpp"

#include <string>

#include "distance_format.hpp"
#include "text_catalog.hpp"
#include "time_format.hpp"
#include "utf8.hpp"

namespace yarc {

namespace {

/** Anzahl Zeichen (Codepoints) eines UTF-8-Abschnitts. */
size_t chars(std::string_view s)
{
    const std::string tmp(s); // utf8::length braucht ein Nullbyte am Ende
    return utf8::length(tmp.c_str());
}

/** Byte-Länge der ersten n Zeichen eines UTF-8-Abschnitts. */
size_t bytesOf(std::string_view s, size_t n)
{
    const std::string tmp(s);
    const char *p = tmp.c_str();
    for (size_t i = 0; i < n && utf8::next(p);) i++;
    return static_cast<size_t>(p - tmp.c_str());
}

/** Zahl als Text. */
std::string num(int v) { return std::to_string(v); }

/** Wegpunkt-Zeile „Wegpunkt 2/5“. */
std::string waypointLine(const GameEngine &e, int index, Lang lang)
{
    return TextCatalog::get(TextId::Waypoint, lang, {num(index + 1), num(e.adventure().waypointCount())});
}

} // namespace

DisplayLines GameTexts::wrap(std::string_view text, int width)
{
    DisplayLines out;
    const size_t w = static_cast<size_t>(width);
    size_t pos = 0;
    while (pos <= text.size()) {
        // Eine Zeile der Nachricht (bis '\n')
        size_t nl = text.find('\n', pos);
        if (nl == std::string_view::npos) nl = text.size();
        std::string_view para = text.substr(pos, nl - pos);
        if (chars(para) <= w) {
            out.add(std::string(para)); // passt: unverändert, auch Leerzeilen
        } else {
            std::string cur;
            size_t curChars = 0;
            size_t i = 0;
            while (i < para.size()) {
                // nächstes Wort
                while (i < para.size() && para[i] == ' ') i++;
                size_t j = para.find(' ', i);
                if (j == std::string_view::npos) j = para.size();
                std::string_view word = para.substr(i, j - i);
                i = j;
                if (word.empty()) break;
                size_t wc = chars(word);
                if (curChars > 0 && curChars + 1 + wc <= w) {
                    cur += ' ';
                    cur += word;
                    curChars += 1 + wc;
                    continue;
                }
                if (curChars > 0) out.add(cur);
                cur.clear();
                curChars = 0;
                // Wort länger als eine Zeile: hart teilen
                while (wc > w) {
                    const size_t b = bytesOf(word, w);
                    out.add(std::string(word.substr(0, b)));
                    word.remove_prefix(b);
                    wc -= w;
                }
                cur = std::string(word);
                curChars = wc;
            }
            if (curChars > 0) out.add(cur);
        }
        if (nl == text.size()) break;
        pos = nl + 1;
    }
    return out;
}

DisplayLines GameTexts::idle(const GameEngine &e)
{
    DisplayLines out;
    const Adventure &a = e.adventure();
    if (a.empty()) return out;
    const Lang lang = a.settings.language;
    if (e.state().finished) {
        out.add(TextCatalog::get(TextId::BoxOpen, lang));
        return out;
    }
    out.add(waypointLine(e, e.state().waypoint, lang));
    if (!e.active().messages.start.empty()) out.add(wrap(e.active().messages.start.view()));
    return out;
}

DisplayLines GameTexts::result(const GameEngine &e, const EvalResult &r, UtcTime now, bool yards)
{
    DisplayLines out;
    const Adventure &a = e.adventure();
    if (a.empty()) return out;
    const Settings &st = a.settings;
    const Lang lang = st.language;
    const Waypoint &wp = a.waypoints[r.waypoint]; // ausgewerteter, nicht der neue Wegpunkt
    auto when = [&](UtcTime t) { return TimeFormat::formatWhen(t, wp.window.offsetMin, now, st); };

    switch (r.outcome) {
    case Outcome::NoAdventure:
        break;
    case Outcome::AlreadyFinished:
        out = idle(e);
        break;
    case Outcome::Locked:
        out.add(TextCatalog::get(TextId::NoAttempts1, lang));
        out.add(TextCatalog::get(TextId::NoAttempts2, lang));
        break;
    case Outcome::TooLate:
        if (!wp.messages.tooLate.empty()) {
            out = wrap(wp.messages.tooLate.view());
        } else {
            out.add(TextCatalog::get(TextId::TooLate, lang));
            out.add(TextCatalog::get(TextId::TimeWasUntil, lang));
            out.add(when(wp.window.to));
        }
        break;
    case Outcome::TooEarly: {
        out.add(TextCatalog::get(TextId::RightPlace, lang));
        if (!wp.messages.tooEarly.empty()) out.add(wrap(wp.messages.tooEarly.view()));
        else out.add(TextCatalog::get(TextId::TooEarly, lang));
        // „ab …“ bleibt in den ersten vier Zeilen sichtbar (App: take(4))
        if (out.count > 3) out.count = 3;
        out.add(TextCatalog::get(TextId::From, lang, {when(wp.window.from)}));
        break;
    }
    case Outcome::Finished:
        if (!wp.messages.reached.empty()) out = wrap(wp.messages.reached.view());
        else out.add(TextCatalog::get(TextId::WellDone, lang));
        break;
    case Outcome::Reached:
        out.add(TextCatalog::get(TextId::Reached, lang));
        if (!wp.messages.reached.empty()) {
            out.add(wrap(wp.messages.reached.view()));
        } else {
            out.add(TextCatalog::get(TextId::Next, lang, {num(r.waypoint + 2), num(a.waypointCount())}));
        }
        break;
    case Outcome::Distance: {
        out.add(waypointLine(e, r.waypoint, lang));
        out.add(DistanceFormat::sentence(DistanceFormat::format(r.distanceM, st.units, lang, yards), lang));
        if (r.window == WindowHint::From) out.add(TextCatalog::get(TextId::From, lang, {when(wp.window.from)}));
        if (r.window == WindowHint::Until) out.add(TextCatalog::get(TextId::Until, lang, {when(wp.window.to)}));
        if (r.attemptsLeft >= 0) out.add(TextCatalog::get(TextId::Attempts, lang, {num(r.attemptsLeft)}));
        break;
    }
    }
    return out;
}

} // namespace yarc
