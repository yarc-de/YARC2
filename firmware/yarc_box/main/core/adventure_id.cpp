/**
 * @file    adventure_id.cpp
 * @brief   Kennung eines Abenteuers, siehe adventure_id.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "adventure_id.hpp"

namespace yarc {

uint32_t AdventureId::crc32(uint32_t crc, const void *data, size_t len)
{
    // Bitweise ohne Tabelle: wenige hundert Byte je Abenteuer, Tempo egal.
    const auto *p = static_cast<const uint8_t *>(data);
    crc = ~crc;
    for (size_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

uint32_t AdventureId::of(const Adventure &a)
{
    if (a.empty()) return 0;
    uint32_t c = 0;
    // Felder einzeln, nicht ganze Structs: Füllbytes und Reste in den
    // Textpuffern sollen die Kennung nicht verändern.
    auto str = [&c](std::string_view s) {
        c = crc32(c, s.data(), s.size());
        c = crc32(c, "\0", 1); // Trenner, damit „ab“+„c“ ≠ „a“+„bc“
    };
    auto val = [&c](const auto &v) { c = crc32(c, &v, sizeof v); };

    str(a.title.view());
    const Settings &s = a.settings;
    val(s.language);
    val(s.units);
    val(s.maxAttemptsTotal);
    str(s.rescueCode.view());
    val(s.autoNext);
    val(a.count);
    for (int i = 0; i < a.count; i++) {
        const Waypoint &w = a.waypoints[i];
        val(w.target.lat);
        val(w.target.lon);
        val(w.radiusM);
        val(w.maxAttempts);
        val(w.hasWindow);
        if (w.hasWindow) {
            val(w.window.from);
            val(w.window.to);
        }
        str(w.messages.start.view());
        str(w.messages.reached.view());
        str(w.messages.tooEarly.view());
        str(w.messages.tooLate.view());
    }
    return c == 0 ? 1 : c; // 0 bleibt „kein Abenteuer“
}

} // namespace yarc
