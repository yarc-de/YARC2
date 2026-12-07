/**
 * @file    test_game_texts.cpp
 * @brief   Tests der Display-Zeilen (gleiche Zeilen wie die App).
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "game_texts.hpp"
#include "mini_test.hpp"
#include "test_support.hpp"

using namespace yarc;
using test::north;
using test::wpPos;

namespace {
const UtcTime kNow = test::xmas(12, 0);

/** Zeilen zu einem Text zusammenfügen, '|' als Trenner (für kompakte Vergleiche). */
std::string join(const DisplayLines &l)
{
    std::string s;
    for (int i = 0; i < l.count; i++) s += (i ? "|" : "") + l.line[i];
    return s;
}
} // namespace

TEST(wrap_lines)
{
    CHECK_EQ(join(GameTexts::wrap("Kurz")), "Kurz");
    CHECK_EQ(join(GameTexts::wrap("Zeile 1\nZeile 2")), "Zeile 1|Zeile 2");
    CHECK_EQ(join(GameTexts::wrap("Geh zur alten Eiche am Bach")), "Geh zur alten|Eiche am Bach");
    // Umlaute zählen als ein Zeichen: 16 Zeichen passen
    CHECK_EQ(join(GameTexts::wrap("Grüße für Jürgen")), "Grüße für Jürgen");
    // Wort länger als eine Zeile wird hart geteilt
    CHECK_EQ(join(GameTexts::wrap("Donaudampfschifffahrt")), "Donaudampfschiff|fahrt");
    CHECK_EQ(join(GameTexts::wrap("")), "");
}

TEST(idle_lines)
{
    Adventure a = test::makeAdventure(3);
    a.waypoints[0].messages.start.assign("Finde den Dom");
    GameEngine e(a);
    CHECK_EQ(join(GameTexts::idle(e)), "Wegpunkt 1/3|Finde den Dom");
    e.evaluate(wpPos(0), kNow);
    CHECK_EQ(join(GameTexts::idle(e)), "Wegpunkt 2/3");
}

TEST(result_distance_lines)
{
    Adventure a = test::makeAdventure(3);
    a.waypoints[0].maxAttempts = 5;
    a.waypoints[0].hasWindow = true;
    a.waypoints[0].window = {test::xmas(10, 0), test::xmas(14, 0), 60};
    GameEngine e(a);
    const EvalResult r = e.evaluate(north(wpPos(0), -350), kNow);
    CHECK_EQ(join(GameTexts::result(e, r, kNow)), "Wegpunkt 1/3|Noch 350 m|bis 14:00 Uhr|Versuche: 4");
}

TEST(result_distance_english_imperial)
{
    Adventure a = test::makeAdventure(2);
    a.settings.language = Lang::En;
    a.settings.units = Units::Imperial;
    GameEngine e(a);
    const EvalResult r = e.evaluate(north(wpPos(0), -1700), kNow);
    CHECK_EQ(join(GameTexts::result(e, r, kNow)), "Waypoint 1/2|About 1.1 mi");
}

TEST(result_reached_and_finished)
{
    Adventure a = test::makeAdventure(2);
    GameEngine e(a);
    EvalResult r = e.evaluate(wpPos(0), kNow);
    CHECK_EQ(join(GameTexts::result(e, r, kNow)), "** Erreicht! **|Weiter: WP 2/2");
    r = e.evaluate(wpPos(1), kNow);
    CHECK_EQ(join(GameTexts::result(e, r, kNow)), "** Geschafft! **");
    r = e.evaluate(wpPos(1), kNow);
    CHECK_EQ(join(GameTexts::result(e, r, kNow)), "Box ist offen");

    Adventure b = test::makeAdventure(2);
    b.waypoints[0].messages.reached.assign("Super!\nWeiter zur Brücke");
    b.waypoints[1].messages.reached.assign("Der Schatz ist dein");
    GameEngine f(b);
    r = f.evaluate(wpPos(0), kNow);
    CHECK_EQ(join(GameTexts::result(f, r, kNow)), "** Erreicht! **|Super!|Weiter zur|Brücke");
    r = f.evaluate(wpPos(1), kNow);
    CHECK_EQ(join(GameTexts::result(f, r, kNow)), "Der Schatz ist|dein");
}

TEST(result_time_window_texts)
{
    Adventure a = test::makeAdventure(2);
    a.waypoints[0].hasWindow = true;
    a.waypoints[0].window = {test::xmas(10, 0), test::xmas(14, 0), 60};
    GameEngine e(a);
    EvalResult r = e.evaluate(wpPos(0), test::xmas(9, 0));
    CHECK_EQ(join(GameTexts::result(e, r, test::xmas(9, 0))), "Richtiger Ort!|Aber zu früh.|ab 10:00 Uhr");
    r = e.evaluate(wpPos(0), test::xmas(15, 0));
    CHECK_EQ(join(GameTexts::result(e, r, test::xmas(15, 0))), "Zu spät!|Zeit war bis|14:00 Uhr");
    // Am Vortag mit Datum
    r = e.evaluate(north(wpPos(0), -500), test::xmas(9, 0) - 86400);
    CHECK_EQ(join(GameTexts::result(e, r, test::xmas(9, 0) - 86400)), "Wegpunkt 1/2|Noch 500 m|ab 24.12. 10:00");
    // Eigene Texte des Planers
    a.waypoints[0].messages.tooLate.assign("Schade, vorbei");
    a.waypoints[0].messages.tooEarly.assign("Komm wieder");
    GameEngine f(a);
    r = f.evaluate(wpPos(0), test::xmas(15, 0));
    CHECK_EQ(join(GameTexts::result(f, r, kNow)), "Schade, vorbei");
    r = f.evaluate(wpPos(0), test::xmas(9, 0));
    CHECK_EQ(join(GameTexts::result(f, r, test::xmas(9, 0))), "Richtiger Ort!|Komm wieder|ab 10:00 Uhr");
}

TEST(result_locked)
{
    Adventure a = test::makeAdventure(2);
    a.settings.language = Lang::Fr;
    a.waypoints[0].maxAttempts = 1;
    GameEngine e(a);
    EvalResult r = e.evaluate(north(wpPos(0), -500), kNow);
    CHECK_EQ(join(GameTexts::result(e, r, kNow)), "Étape 1/2|Encore 500 m|Essais : 0");
    r = e.evaluate(wpPos(0), kNow);
    CHECK_EQ(join(GameTexts::result(e, r, kNow)), "Plus d'essais|restants");
}
