/**
 * @file    time_format.hpp
 * @brief   Zeitpunkte fürs Display (Zeitfenster), wie formatWhen in der App.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once
#include <string>

#include "adventure.hpp"
#include "utc_time.hpp"

namespace yarc {

class TimeFormat {
public:
    /**
     * @brief Zeitpunkt in Ortszeit der Planung, heute nur mit Uhrzeit, sonst mit Datum.
     *
     * Beispiele: „14:00 Uhr“, „2:30 PM“, „24.12. 14:00“, „12/24 2:30PM“, „12-24 14:00“.
     * Höchstens 12 Zeichen. Ob es „heute“ ist, entscheidet das Datum in derselben Ortszeit.
     * @param t         Zeitpunkt
     * @param offsetMin UTC-Offset der Planung in Minuten (TimeWindow::offsetMin)
     * @param now       aktuelle Zeit (UTC aus dem GPS)
     * @param s         Einstellungen (Sprache, Uhrzeit- und Datumsformat)
     */
    static std::string formatWhen(UtcTime t, int offsetMin, UtcTime now, const Settings &s);
};

} // namespace yarc
