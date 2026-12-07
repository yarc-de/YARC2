/**
 * @file    test_storage_core.cpp
 * @brief   Tests für Abenteuer-Kennung, Protokolleintrag und Ringpuffer.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "adventure_id.hpp"
#include "log_entry.hpp"
#include "mini_test.hpp"
#include "test_support.hpp"

using namespace yarc;

TEST(crc32_reference)
{
    // Prüfwert aus der Norm: CRC32("123456789") = 0xCBF43926
    CHECK_EQ(AdventureId::crc32(0, "123456789", 9), 0xCBF43926u);
    // In Stücken gerechnet ergibt dasselbe
    CHECK_EQ(AdventureId::crc32(AdventureId::crc32(0, "1234", 4), "56789", 5), 0xCBF43926u);
}

TEST(adventure_id_changes_with_content)
{
    Adventure empty;
    CHECK_EQ(AdventureId::of(empty), 0u);
    Adventure a = test::makeAdventure(3);
    const uint32_t id = AdventureId::of(a);
    CHECK(id != 0);
    Adventure b = a;
    CHECK_EQ(AdventureId::of(b), id); // gleicher Inhalt, gleiche Kennung
    b.waypoints[2].radiusM = 60;
    CHECK(AdventureId::of(b) != id);
    b = a;
    b.waypoints[0].messages.start.assign("Neu");
    CHECK(AdventureId::of(b) != id);
    b = a;
    b.settings.autoNext = true;
    CHECK(AdventureId::of(b) != id);
    // Reste im Textpuffer nach einem kürzeren Text ändern nichts
    b = a;
    b.title.assign("Testabenteuer XXL");
    b.title.assign("Testabenteuer");
    CHECK_EQ(AdventureId::of(b), id);
}

TEST(adventure_clear_in_place)
{
    static Adventure a; // static: wie auf der Box nicht auf dem Stack
    a = test::makeAdventure(3);
    a.waypoints[1].messages.start.assign("Text");
    a.settings.autoNext = true;
    a.clear();
    CHECK(a.empty());
    CHECK(a.title.empty());
    CHECK(a.waypoints[1].messages.start.empty());
    CHECK(!a.settings.autoNext);
    CHECK_EQ(a.waypoints[1].radiusM, kDefaultRadiusM);
    CHECK(sizeof(Adventure) > 8192); // Grund für clear(): größer als der Stack des Ablauf-Tasks
}

TEST(log_entry_from_result)
{
    EvalResult r;
    r.outcome = Outcome::Distance;
    r.counted = true;
    r.distanceM = 349.6;
    r.waypoint = 1;
    r.attemptsLeft = 2;
    const LogEntry e = LogEntry::fromResult(r, {50.9413, 6.9583}, 1798117200, 8, 1.04f, 3870, true);
    CHECK_EQ(e.result, LogResult::Counted);
    CHECK_EQ(e.distanceM, 350u);
    CHECK_EQ(e.lat1e7, 509413000);
    CHECK_EQ(static_cast<int>(e.hdop10), 10);
    CHECK_EQ(static_cast<int>(e.attemptsLeft), 2);
    CHECK_EQ(static_cast<int>(e.flags), kLogSimulated | kLogHasPos);
    CHECK_NEAR(e.pos().lon, 6.9583, 1e-7);
    r.counted = false;
    CHECK_EQ(LogEntry::fromResult(r, {}, 0, 0, 0, 0, false).result, LogResult::NotCounted);
    r.attemptsLeft = -1;
    CHECK_EQ(static_cast<int>(LogEntry::fromResult(r, {}, 0, 0, 0, 0, false).attemptsLeft), 0xFF);
    const LogEntry g = LogEntry::gpsFailure(true, 0, 0, 0, 99.9f, 0, false);
    CHECK_EQ(g.result, LogResult::NoGps);
    CHECK_EQ(static_cast<int>(g.hdop10), 255);
    CHECK_EQ(static_cast<int>(g.flags), 0);
}

TEST(log_ring)
{
    LogRing ring;
    CHECK_EQ(ring.slotOf(0), -1);
    for (int i = 0; i < LogRing::kCapacity; i++) CHECK_EQ(ring.push(), i);
    CHECK_EQ(ring.count(), LogRing::kCapacity);
    CHECK_EQ(ring.slotOf(0), 0);
    // Voll: der älteste Platz wird überschrieben, der Anfang wandert mit
    CHECK_EQ(ring.push(), 0);
    CHECK_EQ(ring.push(), 1);
    CHECK_EQ(ring.count(), LogRing::kCapacity);
    CHECK_EQ(ring.slotOf(0), 2);                     // ältester
    CHECK_EQ(ring.slotOf(LogRing::kCapacity - 1), 1); // neuester
    ring.restore(5, 3);
    CHECK_EQ(ring.slotOf(2), 7);
    ring.restore(500, 3); // kaputter Kopf
    CHECK_EQ(ring.count(), 0);
}
