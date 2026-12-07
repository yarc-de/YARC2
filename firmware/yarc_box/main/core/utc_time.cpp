/**
 * @file    utc_time.cpp
 * @brief   Kalenderrechnung, siehe utc_time.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Algorithmen „days_from_civil“ und „civil_from_days“ nach Howard Hinnant
 * (gemeinfrei beschrieben), ohne Bibliotheksfunktionen wie timegm, die es
 * auf der Box nicht in jeder Form gibt.
 */
#include "utc_time.hpp"

namespace yarc {

namespace {

/** Tage seit 1970-01-01 für ein Datum. */
int64_t daysFromCivil(int y, int m, int d)
{
    y -= m <= 2; // Jahr beginnt rechnerisch im März (Schalttag am Ende)
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const int64_t yoe = y - era * 400;                                  // 0–399
    const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; // 0–365
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;          // 0–146096
    return era * 146097 + doe - 719468;
}

/** Datum zu Tagen seit 1970-01-01. */
void civilFromDays(int64_t z, int &y, int &m, int &d)
{
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const int64_t doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    y = static_cast<int>(yoe + era * 400 + (m <= 2));
}

} // namespace

UtcTime toUtc(const CivilTime &c, int offsetMin)
{
    const int64_t days = daysFromCivil(c.year, c.month, c.day);
    return days * 86400 + c.hour * 3600 + c.minute * 60 + c.second - int64_t{offsetMin} * 60;
}

CivilTime toCivil(UtcTime t, int offsetMin)
{
    const int64_t local = t + int64_t{offsetMin} * 60;
    int64_t days = local / 86400;
    int64_t secs = local % 86400;
    if (secs < 0) { secs += 86400; days--; } // vor 1970: nach unten runden
    CivilTime c{};
    civilFromDays(days, c.year, c.month, c.day);
    c.hour = static_cast<int>(secs / 3600);
    c.minute = static_cast<int>(secs / 60 % 60);
    c.second = static_cast<int>(secs % 60);
    return c;
}

} // namespace yarc
