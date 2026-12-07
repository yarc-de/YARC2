/**
 * @file    test_sim_script.cpp
 * @brief   Spielt das Simulationsskript des Test-Abenteuers durch, wie der
 *          BoxController es tut (inklusive autoNext), und prüft die Anzeige.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include <string>

#include "game_texts.hpp"
#include "mini_test.hpp"
#include "test_adventure.hpp"

using namespace yarc;

namespace {
std::string join(const DisplayLines &l)
{
    std::string s;
    for (int i = 0; i < l.count; i++) s += (i ? "|" : "") + l.line[i];
    return s;
}
} // namespace

TEST(sim_script_walkthrough)
{
    Adventure a;
    TestAdventure::build(a);
    GameEngine e(a);
    SimScript script;
    UtcTime now = TestAdventure::simStartTime();

    // Ein Schritt wie BoxController::startMeasurement + onMeasurement (+ autoNext)
    auto step = [&]() {
        const SimStep s = script.next();
        if (s.localMinute >= 0) now = TestAdventure::atLocalMinute(now, s.localMinute);
        const GeoPoint pos = TestAdventure::north(a.waypoints[s.waypoint].target, s.northM);
        EvalResult r = e.evaluate(pos, now);
        std::string out = join(GameTexts::result(e, r, now));
        if (r.continueNext) {
            out += " >> " + join(GameTexts::idle(e));
            r = e.evaluate(pos, now, EvalMode::Free);
            out += " >> " + join(GameTexts::result(e, r, now));
        }
        return out;
    };

    CHECK_EQ(join(GameTexts::idle(e)), "Wegpunkt 1/3|Finde den Dom");
    CHECK_EQ(step(), "Wegpunkt 1/3|Noch ca. 3 km");
    CHECK_EQ(step(), "Wegpunkt 1/3|Noch 350 m");
    CHECK_EQ(step(), "Wegpunkt 1/3|Noch 330 m");
    CHECK_EQ(e.state().attemptsTotal, 2); // 50-m-Regel
    CHECK_EQ(step(), "** Erreicht! **|Gut gemacht!|Auf zum Turm >> Wegpunkt 2/3|Zum Turm|16 bis 18 Uhr"
                     " >> Wegpunkt 2/3|Noch 990 m|ab 16:00 Uhr|Versuche: 3");
    CHECK_EQ(step(), "Richtiger Ort!|Aber zu früh.|ab 16:00 Uhr");
    CHECK_EQ(step(), "Wegpunkt 2/3|Noch 600 m|bis 18:00 Uhr|Versuche: 2");
    CHECK_EQ(step(), "Wegpunkt 2/3|Noch 150 m|bis 18:00 Uhr|Versuche: 1");
    CHECK_EQ(step(), "** Erreicht! **|Weiter: WP 3/3 >> Wegpunkt 3/3|Letzte Etappe! >> Wegpunkt 3/3|Noch 960 m");
    CHECK_EQ(step(), "Der Schatz|ist dein!");
    CHECK_EQ(e.phase(), Phase::Finished);
    CHECK_EQ(step(), "Box ist offen"); // Skript bleibt am Ende stehen
}

TEST(sim_script_sync_after_restart)
{
    SimScript s;
    s.syncTo(1); // gespeicherter Stand: Wegpunkt 2 aktiv
    CHECK_EQ(s.index(), 4);
    CHECK_EQ(static_cast<int>(s.next().waypoint), 1);
    s.syncTo(0); // nie zurück
    CHECK_EQ(s.index(), 5);
    s.syncTo(9); // hinter dem Ende: letzter Schritt
    CHECK_EQ(s.index(), SimScript::count() - 1);
}
