/**
 * @file    test_support.hpp
 * @brief   Hilfen für die Tests: Testabenteuer und Positionen in bekanntem Abstand.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once
#include "adventure.hpp"
#include "geo.hpp"
#include "utc_time.hpp"

namespace test {

/** Meter je Grad Breite bei Erdradius 6 371 000 m. */
constexpr double kMPerDegLat = 6371000.0 * 3.14159265358979323846 / 180.0;

/** Punkt m Meter nördlich von p (exakt für die Haversine-Formel). */
inline yarc::GeoPoint north(const yarc::GeoPoint &p, double m) { return {p.lat + m / kMPerDegLat, p.lon}; }

/** Wegpunkte für die Tests: Köln Dom, dann je 1 km weiter nördlich. */
inline yarc::GeoPoint wpPos(int i) { return north({50.9413, 6.9583}, 1000.0 * i); }

/**
 * @brief Abenteuer mit n Wegpunkten (Radius 50 m), Deutsch, metrisch.
 */
inline yarc::Adventure makeAdventure(int n)
{
    yarc::Adventure a;
    a.title.assign("Testabenteuer");
    a.count = static_cast<uint8_t>(n);
    for (int i = 0; i < n; i++) a.waypoints[i].target = wpPos(i);
    return a;
}

/** 24.12.2026 hh:mm Ortszeit mit +01:00. */
inline yarc::UtcTime xmas(int h, int m) { return yarc::toUtc({2026, 12, 24, h, m, 0}, 60); }

} // namespace test
