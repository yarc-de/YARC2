/**
 * @file    time_format.cpp
 * @brief   Zeitpunkte fürs Display, siehe time_format.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "time_format.hpp"

#include <cstdio>

#include "text_catalog.hpp"

namespace yarc {

std::string TimeFormat::formatWhen(UtcTime t, int offsetMin, UtcTime now, const Settings &s)
{
    const CivilTime l = toCivil(t, offsetMin);
    const CivilTime n = toCivil(now, offsetMin);
    const bool today = l.year == n.year && l.month == n.month && l.day == n.day;
    const bool h24 = s.time() == TimeFmt::H24;
    const int h12 = l.hour % 12 == 0 ? 12 : l.hour % 12;
    const char *ap = l.hour < 12 ? "AM" : "PM";

    char hm[8];
    if (h24) std::snprintf(hm, sizeof hm, "%02d:%02d", l.hour, l.minute);
    else std::snprintf(hm, sizeof hm, "%d:%02d", h12, l.minute);

    char out[24];
    if (today) {
        if (!h24) {
            std::snprintf(out, sizeof out, "%s %s", hm, ap);
            return out;
        }
        return TextCatalog::get(TextId::Oclock, s.language, {hm}); // „14:00 Uhr“
    }
    char date[8];
    switch (s.date()) {
    case DateFmt::Dmy: std::snprintf(date, sizeof date, "%02d.%02d.", l.day, l.month); break;
    case DateFmt::Mdy: std::snprintf(date, sizeof date, "%d/%d", l.month, l.day); break;
    case DateFmt::Ymd: std::snprintf(date, sizeof date, "%02d-%02d", l.month, l.day); break;
    }
    // 12 h ohne Leerzeichen vor AM/PM, damit es in eine Zeile passt (wie die App)
    if (h24) std::snprintf(out, sizeof out, "%s %s", date, hm);
    else std::snprintf(out, sizeof out, "%s %s%s", date, hm, ap);
    return out;
}

} // namespace yarc
