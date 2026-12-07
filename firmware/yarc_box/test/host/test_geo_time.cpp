/**
 * @file    test_geo_time.cpp
 * @brief   Tests für Entfernung, Mittelung und Kalenderrechnung.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "geo.hpp"
#include "mini_test.hpp"
#include "test_support.hpp"
#include "utc_time.hpp"

using namespace yarc;

TEST(distance_known_values)
{
    // Köln Dom → Düsseldorf Rheinturm, Haversine-Wert (wie die App)
    CHECK_NEAR(GeoMath::distanceM({50.9413, 6.9583}, {51.2180, 6.7618}), 33690.85, 0.01); // Wert der App (distance.dart)
    CHECK_NEAR(GeoMath::distanceM({0, 0}, {0, 1}), test::kMPerDegLat, 0.01);
    CHECK_NEAR(GeoMath::distanceM({50, 7}, {50, 7}), 0, 1e-9);
    // Gegenpunkte: keine NaN durch Rundung
    CHECK_NEAR(GeoMath::distanceM({0, 0}, {0, 180}), 3.14159265358979 * 6371000, 1);
}

TEST(distance_north_helper)
{
    const GeoPoint p{50.9413, 6.9583};
    CHECK_NEAR(GeoMath::distanceM(p, test::north(p, 49.0)), 49.0, 0.001);
    CHECK_NEAR(GeoMath::distanceM(p, test::north(p, 1234.5)), 1234.5, 0.001);
}

TEST(average_simple_and_dateline)
{
    const GeoPoint a[] = {{50, 7}, {50.0002, 7.0002}, {49.9998, 6.9998}};
    const GeoPoint m = GeoMath::average(a, 3);
    CHECK_NEAR(m.lat, 50, 1e-9);
    CHECK_NEAR(m.lon, 7, 1e-9);
    // Datumsgrenze: Mittel von 179,9° und -179,9° ist ±180°, nicht 0°
    const GeoPoint b[] = {{0, 179.9}, {0, -179.9}};
    CHECK_NEAR(std::fabs(GeoMath::average(b, 2).lon), 180, 1e-9);
    CHECK_NEAR(GeoMath::average(nullptr, 0).lat, 0, 0);
}

TEST(civil_roundtrip)
{
    CHECK_EQ(toUtc({1970, 1, 1, 0, 0, 0}), 0);
    CHECK_EQ(toUtc({2026, 12, 24, 14, 0, 0}, 60), 1798117200); // 13:00 UTC
    const CivilTime c = toCivil(1798117200, 60);
    CHECK_EQ(c.year, 2026);
    CHECK_EQ(c.month, 12);
    CHECK_EQ(c.day, 24);
    CHECK_EQ(c.hour, 14);
    // Schaltjahr, Monatswechsel, negativer Offset
    CHECK_EQ(toCivil(toUtc({2028, 2, 29, 23, 30, 0}), 60).month, 3);
    CHECK_EQ(toCivil(toUtc({2026, 1, 1, 2, 0, 0}), -300).day, 31);
    CHECK_EQ(toCivil(-1).year, 1969);
}
