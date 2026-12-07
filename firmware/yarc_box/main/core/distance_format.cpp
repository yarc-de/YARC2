/**
 * @file    distance_format.cpp
 * @brief   Entfernungsstufen und Zahlenformat, siehe distance_format.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "distance_format.hpp"

#include <cmath>
#include <cstdio>

#include "text_catalog.hpp"

namespace yarc {

namespace {

constexpr double kMetersPerMile = 1609.344;
constexpr double kMetersPerFoot = 0.3048;
constexpr double kMetersPerYard = 0.9144;

/** Eine Stufe: ab fromM (einschließlich), Einheit und Schrittweite. */
struct Tier {
    double fromM;
    bool approx;
    const char *unit;
    double step;   ///< Schrittweite in der Anzeigeeinheit
    double perUnit; ///< Meter je Anzeigeeinheit
};

// Absteigend sortiert, die erste passende Stufe gilt (wie firstWhere in der App).
constexpr Tier kMetric[] = {
    {2000, true, "km", 1, 1000},
    {1000, true, "km", 0.1, 1000},
    {0, false, "m", 1, 1},
};
constexpr Tier kImperial[] = {
    {1.25 * kMetersPerMile, true, "mi", 1, kMetersPerMile},
    {0.6 * kMetersPerMile, true, "mi", 0.1, kMetersPerMile},
    {0, false, "ft", 1, kMetersPerFoot},
};

} // namespace

DistanceText DistanceFormat::format(double meters, Units units, Lang lang, bool yards)
{
    const Tier *tiers = units == Units::Metric ? kMetric : kImperial;
    Tier t = tiers[2];
    for (int i = 0; i < 3; i++) {
        if (meters >= tiers[i].fromM) { t = tiers[i]; break; }
    }
    if (yards && t.perUnit == kMetersPerFoot) { t.unit = "yd"; t.perUnit = kMetersPerYard; }
    const double inUnit = meters / t.perUnit;
    // Mathematisch runden (0,5 aufwärts). Kleiner Zuschlag gegen Gleitkommafehler
    // (12,45 km / 0,1 = 124,4999…), gleiche Rechnung wie die App.
    const double steps = std::floor(inUnit / t.step + 0.5 + 1e-9);
    const int decimals = t.step < 1 ? 1 : 0;
    DistanceText d;
    d.approx = t.approx;
    d.value = formatNumber(steps * t.step, decimals, lang) + " " + t.unit;
    return d;
}

std::string DistanceFormat::sentence(const DistanceText &d, Lang lang)
{
    return TextCatalog::get(d.approx ? TextId::DistApprox : TextId::Dist, lang, {d.value});
}

std::string DistanceFormat::formatNumber(double v, int decimals, Lang lang)
{
    char raw[32];
    std::snprintf(raw, sizeof raw, decimals > 0 ? "%.1f" : "%.0f", v);
    const char *thousands = lang == Lang::En ? "," : lang == Lang::Fr ? "\xC2\xA0" : ".";
    const char decimal = lang == Lang::En ? '.' : ',';

    std::string_view s(raw);
    std::string out;
    if (!s.empty() && s[0] == '-') { out += '-'; s.remove_prefix(1); }
    const size_t dot = s.find('.');
    const std::string_view intPart = s.substr(0, dot);
    for (size_t i = 0; i < intPart.size(); i++) {
        // Trennzeichen vor jeder Dreiergruppe, gezählt vom Ende der Ganzzahl
        if (i > 0 && (intPart.size() - i) % 3 == 0) out += thousands;
        out += intPart[i];
    }
    if (dot != std::string_view::npos) {
        out += decimal;
        out += s.substr(dot + 1);
    }
    return out;
}

} // namespace yarc
