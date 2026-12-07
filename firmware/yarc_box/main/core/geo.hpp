/**
 * @file    geo.hpp
 * @brief   Geografische Punkte und Entfernung (Großkreis, Haversine).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once

namespace yarc {

/** Position in Grad (WGS84), Norden und Osten positiv. */
struct GeoPoint {
    double lat = 0;
    double lon = 0;

    bool operator==(const GeoPoint &) const = default;
};

class GeoMath {
public:
    /** Erdradius wie in der App (distance.dart). */
    static constexpr double kEarthRadiusM = 6371000.0;

    /**
     * @brief Luftlinie zwischen zwei Punkten (Haversine), gleiche Formel wie die App.
     * @return Entfernung in Metern
     */
    static double distanceM(const GeoPoint &a, const GeoPoint &b);

    /**
     * @brief Mittelwert mehrerer Positionen (GPS-Mittelung, Firmware-Konzept 6.2).
     *
     * Einfacher Mittelwert der Koordinaten. Für die wenigen Meter einer Messreihe
     * ist das genau genug. Der Sprung über ±180° Länge ist berücksichtigt.
     * @param p Positionen
     * @param n Anzahl (n = 0 ergibt 0/0)
     */
    static GeoPoint average(const GeoPoint *p, int n);
};

} // namespace yarc
