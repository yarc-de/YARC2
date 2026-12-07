/**
 * @file    test_adventure.cpp
 * @brief   Test-Abenteuer und Simulationsskript, siehe test_adventure.hpp.
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "test_adventure.hpp"

#include <iterator>

namespace yarc {

namespace {

/** Meter je Grad Breite (Erdradius wie GeoMath). */
constexpr double kMPerDegLat = GeoMath::kEarthRadiusM * 3.14159265358979323846 / 180.0;

constexpr GeoPoint kStart{50.9413, 6.9583}; // Kölner Dom

/** Minuten nach Mitternacht. */
constexpr int16_t hm(int h, int m) { return static_cast<int16_t>(h * 60 + m); }

// Ablauf eines Durchgangs, Kommentar = erwartete Anzeige.
constexpr SimStep kScript[] = {
    {0, 2600, hm(15, 0)},  // „Noch ca. 3 km“, Versuch 1
    {0, 350, -1},          // „Noch 350 m“, Versuch 2
    {0, 330, -1},          // 20 m daneben: zählt nicht (50-m-Regel)
    {0, 10, -1},           // erreicht, autoNext → Wegpunkt 2 „Noch 990 m“, „ab 16:00 Uhr“ (zählt nicht)
    {1, 0, hm(15, 30)},    // „Richtiger Ort! Aber zu früh. ab 16:00 Uhr“
    {1, 600, hm(16, 30)},  // „Noch 600 m“, „bis 18:00 Uhr“, „Versuche: 2“
    {1, 150, -1},          // „Noch 150 m“, „Versuche: 1“
    {1, 40, -1},           // erreicht, autoNext → Wegpunkt 3 „Noch 960 m“
    {2, 5, -1},            // „Der Schatz ist dein!“ (Box öffnet ab 4c)
};

} // namespace

GeoPoint TestAdventure::north(const GeoPoint &p, double m) { return {p.lat + m / kMPerDegLat, p.lon}; }

UtcTime TestAdventure::simStartTime() { return toUtc({2026, 12, 24, 15, 0, 0}, kOffsetMin); }

UtcTime TestAdventure::atLocalMinute(UtcTime ref, int minute)
{
    CivilTime c = toCivil(ref, kOffsetMin);
    c.hour = minute / 60;
    c.minute = minute % 60;
    c.second = 0;
    return toUtc(c, kOffsetMin);
}

void TestAdventure::build(Adventure &a)
{
    a.clear(); // nicht „a = Adventure{}“: 9,5 KB auf dem Stack (siehe Adventure::clear)
    a.title.assign("YARC Testrunde am Dom");
    a.settings.language = Lang::De;
    a.settings.units = Units::Metric;
    a.settings.autoNext = true;
    a.settings.rescueCode.assign("1234");
    a.count = 3;

    Waypoint &w1 = a.waypoints[0];
    w1.title.assign("Dom");
    w1.target = kStart;
    w1.messages.start.assign("Finde den Dom");
    w1.messages.reached.assign("Gut gemacht!\nAuf zum Turm");

    Waypoint &w2 = a.waypoints[1];
    w2.title.assign("Turm");
    w2.target = north(kStart, 1000);
    w2.maxAttempts = 3;
    w2.hasWindow = true;
    w2.window = {toUtc({2026, 12, 24, 16, 0, 0}, kOffsetMin), toUtc({2026, 12, 24, 18, 0, 0}, kOffsetMin), kOffsetMin};
    w2.messages.start.assign("Zum Turm\n16 bis 18 Uhr");

    Waypoint &w3 = a.waypoints[2];
    w3.title.assign("Schatz");
    w3.target = north(kStart, 2000);
    w3.messages.start.assign("Letzte Etappe!");
    w3.messages.reached.assign("Der Schatz\nist dein!");
}

void SimScript::syncTo(int waypoint)
{
    int i = index_;
    while (i < count() - 1 && kScript[i].waypoint < waypoint) i++;
    index_ = i;
}

int SimScript::count() { return static_cast<int>(std::size(kScript)); }

SimStep SimScript::next()
{
    int i = index_;
    if (i >= count()) i = count() - 1; // am Ende stehen bleiben
    else index_ = i + 1;
    return kScript[i];
}

} // namespace yarc
