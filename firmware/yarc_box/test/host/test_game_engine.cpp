/**
 * @file    test_game_engine.cpp
 * @brief   Tests der Spielregeln: Versuche, 50-m-Regel, Zeitfenster, Erreichen,
 *          autoNext, Sperre, Rettungscode, Besitzer und Simulation.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "game_engine.hpp"
#include "mini_test.hpp"
#include "test_support.hpp"

using namespace yarc;
using test::north;
using test::wpPos;

namespace {
const UtcTime kNow = test::xmas(12, 0);
} // namespace

TEST(empty_adventure)
{
    Adventure a; // count = 0
    GameEngine e(a);
    CHECK_EQ(e.phase(), Phase::Empty);
    const EvalResult r = e.evaluate({50, 7}, kNow);
    CHECK_EQ(r.outcome, Outcome::NoAdventure);
    CHECK(!r.stateChanged);
}

TEST(distance_counts_attempt)
{
    const Adventure a = test::makeAdventure(3);
    GameEngine e(a);
    CHECK_EQ(e.phase(), Phase::Ready);
    const EvalResult r = e.evaluate(north(wpPos(0), -300), kNow);
    CHECK_EQ(r.outcome, Outcome::Distance);
    CHECK_NEAR(r.distanceM, 300, 0.01);
    CHECK(r.counted);
    CHECK(r.stateChanged);
    CHECK_EQ(r.attemptsLeft, -1); // unbegrenzt
    CHECK_EQ(e.state().attemptsWaypoint, 1);
    CHECK_EQ(e.state().attemptsTotal, 1);
    CHECK(e.state().hasLast);
}

TEST(repeat_within_50m_does_not_count)
{
    const Adventure a = test::makeAdventure(3);
    GameEngine e(a);
    const GeoPoint p = north(wpPos(0), -300);
    e.evaluate(p, kNow);
    // 49 m weiter: zählt nicht, Entfernung trotzdem angezeigt
    EvalResult r = e.evaluate(north(p, 49), kNow);
    CHECK_EQ(r.outcome, Outcome::Distance);
    CHECK(!r.counted);
    CHECK(!r.stateChanged);
    CHECK_EQ(e.state().attemptsTotal, 1);
    // Genau 50 m zählt auch nicht (≤ wie in der App)
    r = e.evaluate(north(p, 50), kNow);
    CHECK(!r.counted);
    // 51 m zählt, und die neue Stelle ist jetzt die Bezugsposition
    r = e.evaluate(north(p, 51), kNow);
    CHECK(r.counted);
    CHECK_EQ(e.state().attemptsTotal, 2);
    r = e.evaluate(north(p, 51 + 40), kNow);
    CHECK(!r.counted);
}

TEST(reached_advances_and_resets_waypoint_attempts)
{
    Adventure a = test::makeAdventure(3);
    a.waypoints[0].maxAttempts = 5;
    GameEngine e(a);
    e.evaluate(north(wpPos(0), -500), kNow);
    const EvalResult r = e.evaluate(north(wpPos(0), -49), kNow); // im Radius 50 m
    CHECK_EQ(r.outcome, Outcome::Reached);
    CHECK_EQ(r.waypoint, 0);
    CHECK(r.counted); // auch der erfolgreiche Druck ist ein Versuch
    CHECK(r.stateChanged);
    CHECK(!r.continueNext);
    CHECK_EQ(e.state().waypoint, 1);
    CHECK_EQ(e.state().attemptsWaypoint, 0);
    CHECK_EQ(e.state().attemptsTotal, 2);
    CHECK(!e.state().hasLast);
}

TEST(reached_on_radius_edge)
{
    Adventure a = test::makeAdventure(2);
    a.waypoints[0].radiusM = 100;
    GameEngine e(a);
    CHECK_EQ(e.evaluate(north(wpPos(0), 100.5), kNow).outcome, Outcome::Distance);
    CHECK_EQ(e.evaluate(north(wpPos(0), 99.9), kNow).outcome, Outcome::Reached);
}

TEST(reached_counts_even_after_repeat_zone)
{
    // Zweiter Druck im 50-m-Umkreis, aber jetzt im Radius: erreicht, ohne Versuch
    const Adventure a = test::makeAdventure(2);
    GameEngine e(a);
    e.evaluate(north(wpPos(0), -80), kNow);
    const EvalResult r = e.evaluate(north(wpPos(0), -45), kNow);
    CHECK_EQ(r.outcome, Outcome::Reached);
    CHECK(!r.counted);
    CHECK(r.stateChanged);
}

TEST(last_waypoint_opens)
{
    const Adventure a = test::makeAdventure(2);
    GameEngine e(a);
    e.evaluate(wpPos(0), kNow);
    const EvalResult r = e.evaluate(wpPos(1), kNow);
    CHECK_EQ(r.outcome, Outcome::Finished);
    CHECK(r.openBox);
    CHECK(e.state().finished);
    CHECK_EQ(e.phase(), Phase::Finished);
    // Weitere Drücke ändern nichts
    const EvalResult again = e.evaluate(wpPos(0), kNow);
    CHECK_EQ(again.outcome, Outcome::AlreadyFinished);
    CHECK(!again.openBox);
    CHECK(!again.stateChanged);
}

TEST(auto_next)
{
    Adventure a = test::makeAdventure(3);
    a.settings.autoNext = true;
    GameEngine e(a);
    const GeoPoint here = wpPos(0);
    const EvalResult r = e.evaluate(here, kNow);
    CHECK_EQ(r.outcome, Outcome::Reached);
    CHECK(r.continueNext);
    // Die Box misst gleich weiter: zählt nicht, Spielstand bleibt, Entfernung zum neuen Ziel
    const int total = e.state().attemptsTotal;
    const EvalResult n = e.evaluate(here, kNow, EvalMode::Free);
    CHECK_EQ(n.outcome, Outcome::Distance);
    CHECK_EQ(n.waypoint, 1);
    CHECK_NEAR(n.distanceM, 1000, 0.01);
    CHECK(!n.counted);
    CHECK(!n.stateChanged);
    CHECK_EQ(e.state().attemptsTotal, total);
    CHECK(!e.state().hasLast);
    // Beim letzten Wegpunkt gibt es kein „weiter“
    e.evaluate(wpPos(1), kNow);
    const EvalResult last = e.evaluate(wpPos(2), kNow);
    CHECK_EQ(last.outcome, Outcome::Finished);
    CHECK(!last.continueNext);
}

TEST(locks_when_attempts_used_up)
{
    Adventure a = test::makeAdventure(3);
    a.waypoints[0].maxAttempts = 2;
    GameEngine e(a);
    EvalResult r = e.evaluate(north(wpPos(0), -500), kNow);
    CHECK_EQ(r.attemptsLeft, 1);
    CHECK(!r.lockedNow);
    r = e.evaluate(north(wpPos(0), -300), kNow);
    CHECK_EQ(r.outcome, Outcome::Distance); // Entfernung wird noch gezeigt
    CHECK_EQ(r.attemptsLeft, 0);
    CHECK(r.lockedNow);
    CHECK_EQ(e.phase(), Phase::Locked);
    // Jetzt hilft auch der richtige Ort nicht mehr
    r = e.evaluate(wpPos(0), kNow);
    CHECK_EQ(r.outcome, Outcome::Locked);
    CHECK(!r.stateChanged);
}

TEST(last_attempt_can_still_reach)
{
    Adventure a = test::makeAdventure(2);
    a.waypoints[0].maxAttempts = 1;
    GameEngine e(a);
    const EvalResult r = e.evaluate(wpPos(0), kNow);
    CHECK_EQ(r.outcome, Outcome::Reached);
    CHECK_EQ(e.phase(), Phase::Ready); // neuer Wegpunkt ohne Grenze
}

TEST(total_attempt_limit)
{
    Adventure a = test::makeAdventure(3);
    a.settings.maxAttemptsTotal = 3;
    a.waypoints[1].maxAttempts = 5;
    GameEngine e(a);
    e.evaluate(north(wpPos(0), -500), kNow);
    e.evaluate(wpPos(0), kNow); // 2 gezählt, Wegpunkt 2 aktiv
    EvalResult r = e.evaluate(north(wpPos(1), -500), kNow);
    CHECK_EQ(r.attemptsLeft, 0); // min(5 - 1, 3 - 3)
    CHECK(r.lockedNow);
    CHECK_EQ(e.phase(), Phase::Locked);
}

TEST(time_window_too_late)
{
    Adventure a = test::makeAdventure(2);
    a.waypoints[0].hasWindow = true;
    a.waypoints[0].window = {test::xmas(10, 0), test::xmas(14, 0), 60};
    GameEngine e(a);
    // Exakt am Ende ist noch in Ordnung, eine Sekunde danach zu spät
    CHECK_EQ(e.evaluate(north(wpPos(0), -500), test::xmas(14, 0)).window, WindowHint::Until);
    const EvalResult r = e.evaluate(wpPos(0), test::xmas(14, 0) + 1);
    CHECK_EQ(r.outcome, Outcome::TooLate);
    CHECK(!r.counted);
    CHECK_EQ(e.state().waypoint, 0); // bleibt hängen
}

TEST(time_window_too_early)
{
    Adventure a = test::makeAdventure(2);
    a.waypoints[0].hasWindow = true;
    a.waypoints[0].window = {test::xmas(10, 0), test::xmas(14, 0), 60};
    GameEngine e(a);
    // Am Ort, zu früh: zählt nicht
    EvalResult r = e.evaluate(wpPos(0), test::xmas(9, 59));
    CHECK_EQ(r.outcome, Outcome::TooEarly);
    CHECK(!r.counted);
    CHECK_EQ(e.state().attemptsTotal, 0);
    // Zu früh, aber nicht am Ort: zählt normal, mit Zeile „ab …“
    r = e.evaluate(north(wpPos(0), -400), test::xmas(9, 59));
    CHECK_EQ(r.outcome, Outcome::Distance);
    CHECK_EQ(r.window, WindowHint::From);
    CHECK(r.counted);
    // Genau zum Beginn: erreicht
    r = e.evaluate(wpPos(0), test::xmas(10, 0));
    CHECK_EQ(r.outcome, Outcome::Reached);
}

TEST(rescue_code)
{
    Adventure a = test::makeAdventure(2);
    a.waypoints[0].maxAttempts = 1;
    a.settings.rescueCode.assign("12 O3");
    GameEngine e(a);
    e.evaluate(north(wpPos(0), -500), kNow);
    CHECK_EQ(e.phase(), Phase::Locked);
    CHECK(!e.applyRescueCode("1204"));
    CHECK_EQ(e.phase(), Phase::Locked);
    CHECK(e.applyRescueCode("1203")); // Leerzeichen und O/0 egal
    CHECK_EQ(e.phase(), Phase::Ready);
    CHECK_EQ(e.state().attemptsTotal, 0);
    CHECK(!e.state().hasLast);
    // Ohne Rettungscode im Abenteuer hilft keiner
    Adventure b = test::makeAdventure(1);
    GameEngine f(b);
    CHECK(!f.applyRescueCode(""));
    CHECK_EQ(normalizeCode(" ab o1 "), "AB01");
}

TEST(preview_changes_nothing)
{
    const Adventure a = test::makeAdventure(2);
    GameEngine e(a);
    EvalResult r = e.evaluate(north(wpPos(0), -500), kNow, EvalMode::Preview);
    CHECK_EQ(r.outcome, Outcome::Distance);
    CHECK(!r.counted);
    CHECK(!r.stateChanged);
    CHECK_EQ(e.state().attemptsTotal, 0);
    r = e.evaluate(wpPos(0), kNow, EvalMode::Preview);
    CHECK_EQ(r.outcome, Outcome::Reached);
    CHECK_EQ(e.state().waypoint, 0); // „erreicht“ gezeigt, Wegpunkt bleibt
    e.evaluate(wpPos(0), kNow);
    r = e.evaluate(wpPos(1), kNow, EvalMode::Preview);
    CHECK_EQ(r.outcome, Outcome::Finished);
    CHECK(!r.openBox); // Schlussnachricht ohne Servo
    CHECK(!e.state().finished);
}

TEST(free_mode_advances_without_counting)
{
    // Simulation „mit Spielstand“: Wegpunkte schalten weiter, Versuche zählen nicht
    const Adventure a = test::makeAdventure(2);
    GameEngine e(a);
    EvalResult r = e.evaluate(north(wpPos(0), -500), kNow, EvalMode::Free);
    CHECK(!r.counted);
    r = e.evaluate(wpPos(0), kNow, EvalMode::Free);
    CHECK_EQ(r.outcome, Outcome::Reached);
    r = e.evaluate(wpPos(1), kNow, EvalMode::Free);
    CHECK(r.openBox);
    CHECK_EQ(e.state().attemptsTotal, 0);
}

TEST(owner_opened_counts_nothing)
{
    const Adventure a = test::makeAdventure(2);
    GameEngine e(a);
    e.setOwnerOpened(true);
    EvalResult r = e.evaluate(north(wpPos(0), -500), kNow);
    CHECK(!r.counted);
    r = e.evaluate(wpPos(0), kNow);
    CHECK_EQ(e.state().waypoint, 0);
    e.setOwnerOpened(false); // „Verriegeln und fortsetzen“
    r = e.evaluate(north(wpPos(0), -500), kNow);
    CHECK(r.counted);
}

TEST(restart_and_set_state)
{
    const Adventure a = test::makeAdventure(3);
    GameEngine e(a);
    e.markStarted();
    e.evaluate(wpPos(0), kNow);
    e.restart(); // „Verriegeln und neu starten“
    CHECK_EQ(e.state().waypoint, 0);
    CHECK_EQ(e.state().attemptsTotal, 0);
    CHECK(e.state().started);
    // Gespeicherter Stand mit Wegpunkt außerhalb des Abenteuers → Anfang
    GameState s;
    s.waypoint = 7;
    s.attemptsTotal = 3;
    e.setState(s);
    CHECK_EQ(e.state().waypoint, 0);
    CHECK_EQ(e.state().attemptsTotal, 0);
    s.waypoint = 2;
    e.setState(s);
    CHECK_EQ(e.state().waypoint, 2);
    CHECK_EQ(e.state().attemptsTotal, 3);
}
