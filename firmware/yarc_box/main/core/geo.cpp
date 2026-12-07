/**
 * @file    geo.cpp
 * @brief   Entfernung und Mittelung von Positionen, siehe geo.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "geo.hpp"

#include <algorithm>
#include <cmath>

namespace yarc {

namespace {
constexpr double kPi = 3.14159265358979323846;
double rad(double deg) { return deg * kPi / 180.0; }
} // namespace

double GeoMath::distanceM(const GeoPoint &a, const GeoPoint &b)
{
    const double dLat = rad(b.lat - a.lat);
    const double dLon = rad(b.lon - a.lon);
    const double s1 = std::sin(dLat / 2), s2 = std::sin(dLon / 2);
    const double h = s1 * s1 + std::cos(rad(a.lat)) * std::cos(rad(b.lat)) * s2 * s2;
    // min(1, …) gegen Rundungsfehler bei Gegenpunkten (asin außerhalb [-1, 1])
    return 2 * kEarthRadiusM * std::asin(std::min(1.0, std::sqrt(h)));
}

GeoPoint GeoMath::average(const GeoPoint *p, int n)
{
    if (n <= 0) return {};
    double lat = 0, lon = 0;
    for (int i = 0; i < n; i++) {
        lat += p[i].lat;
        // Längen relativ zum ersten Punkt aufsummieren, damit 179,9° und -179,9°
        // nicht zu 0° gemittelt werden.
        double d = p[i].lon - p[0].lon;
        if (d > 180) d -= 360;
        if (d < -180) d += 360;
        lon += d;
    }
    GeoPoint r{lat / n, p[0].lon + lon / n};
    if (r.lon > 180) r.lon -= 360;
    if (r.lon < -180) r.lon += 360;
    return r;
}

} // namespace yarc
