/**
 * @file    test_adventure_codec.cpp
 * @brief   Tests für Abenteuer ↔ CBOR und ISO-Zeiten.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include <string>

#include "adventure_codec.hpp"
#include "adventure_id.hpp"
#include "cbor.hpp"
#include "mini_test.hpp"
#include "test_adventure.hpp"

using namespace yarc;

namespace {
Adventure g_a, g_b; // static: je ca. 9,5 KB (wie auf der Box nicht auf den Stack)

/** Kleines Abenteuer wie von der App (mit Feldern, die nur die App kennt). */
std::string appStyle(const char *radiusKey = "radius", double radius = 40)
{
    CborWriter w;
    w.map(7);
    w.key("schema");
    w.uint(1);
    w.key("id");
    w.text("abc-123");
    w.key("title");
    w.text("Geburtstag");
    w.key("author");
    w.text("Anna");
    w.key("settings");
    w.map(5);
    w.key("language");
    w.text("fr");
    w.key("units");
    w.text("imperial");
    w.key("maxAttemptsTotal");
    w.uint(20);
    w.key("rescueCode");
    w.text("4711");
    w.key("skin");
    w.text("treasure"); // nur App
    w.key("waypoints");
    w.array(2);
    for (int i = 0; i < 2; i++) {
        w.map(6); // title, lat, lon, radius, messages, timeWindow bzw. hint
        w.key("title");
        w.text(i == 0 ? "Eiche" : "Brücke");
        w.key("lat");
        w.real(50.9 + i * 0.01);
        w.key("lon");
        w.real(6.9);
        w.key(radiusKey);
        w.real(radius);
        w.key("messages");
        w.map(2);
        w.key("start");
        w.text(i == 0 ? "Zur Eiche\nam Bach" : "Weiter!");
        w.key("tooEarly");
        w.null();
        if (i == 0) {
            w.key("timeWindow");
            w.map(2);
            w.key("from");
            w.text("2026-12-24T16:00:00.000+01:00");
            w.key("to");
            w.text("2026-12-24T18:00:00+01:00");
        } else {
            w.key("hint");
            w.map(1); // nur App: Karte
            w.key("text");
            w.text("langer Hinweis");
        }
    }
    w.key("finale");
    w.map(1);
    w.key("message");
    w.text("Hurra"); // nur App
    return w.data();
}
} // namespace

TEST(iso_time_parse_and_format)
{
    UtcTime t;
    int16_t off;
    CHECK(AdventureCodec::parseIsoTime("2026-12-24T16:00:00+01:00", t, off));
    CHECK_EQ(t, toUtc({2026, 12, 24, 15, 0, 0}));
    CHECK_EQ(off, 60);
    CHECK(AdventureCodec::parseIsoTime("2026-12-24T15:00:00Z", t, off));
    CHECK_EQ(off, 0);
    CHECK(AdventureCodec::parseIsoTime("2026-07-01T09:30:15.123-04:00", t, off));
    CHECK_EQ(off, -240);
    CHECK_EQ(toCivil(t).hour, 13);
    CHECK(AdventureCodec::parseIsoTime("2026-12-24T16:00", t, off)); // ohne Sekunden, ohne Offset
    CHECK(!AdventureCodec::parseIsoTime("2026-13-24T16:00:00Z", t, off));
    CHECK(!AdventureCodec::parseIsoTime("24.12.2026 16:00", t, off));
    CHECK(!AdventureCodec::parseIsoTime("2026-12-24T16:00:00+0100", t, off));
    CHECK_EQ(AdventureCodec::formatIsoTime(toUtc({2026, 12, 24, 15, 0, 0}), 60), "2026-12-24T16:00:00+01:00");
    CHECK_EQ(AdventureCodec::formatIsoTime(toUtc({2026, 7, 1, 13, 30, 0}), -240), "2026-07-01T09:30:00-04:00");
}

TEST(adventure_decode_app_style)
{
    std::string err;
    CHECK(AdventureCodec::decode(appStyle(), g_a, err));
    CHECK_EQ(err, "");
    CHECK_EQ(std::string(g_a.title.view()), "Geburtstag");
    CHECK(g_a.settings.language == Lang::Fr);
    CHECK(g_a.settings.units == Units::Imperial);
    CHECK_EQ(g_a.settings.maxAttemptsTotal, 20);
    CHECK_EQ(std::string(g_a.settings.rescueCode.view()), "4711");
    CHECK_EQ(g_a.waypointCount(), 2);
    CHECK_NEAR(g_a.waypoints[1].target.lat, 50.91, 1e-9);
    CHECK_NEAR(g_a.waypoints[0].radiusM, 40, 1e-6);
    CHECK(g_a.waypoints[0].hasWindow);
    CHECK_EQ(g_a.waypoints[0].window.offsetMin, 60);
    CHECK_EQ(g_a.waypoints[0].window.from, toUtc({2026, 12, 24, 15, 0, 0}));
    CHECK(!g_a.waypoints[1].hasWindow);
    CHECK_EQ(std::string(g_a.waypoints[0].messages.start.view()), "Zur Eiche\nam Bach");
    CHECK(g_a.waypoints[0].messages.tooEarly.empty());
    CHECK_EQ(std::string(g_a.waypoints[1].title.view()), "Brücke");
}

TEST(adventure_roundtrip_test_adventure)
{
    TestAdventure::build(g_a);
    const std::string bytes = AdventureCodec::encode(g_a);
    std::string err;
    CHECK(AdventureCodec::decode(bytes, g_b, err));
    CHECK_EQ(err, "");
    // gleicher Inhalt = gleiche Kennung (alle spielrelevanten Felder)
    CHECK_EQ(AdventureId::of(g_b), AdventureId::of(g_a));
    CHECK_EQ(AdventureCodec::encode(g_b), bytes);
}

TEST(adventure_decode_rejects)
{
    std::string err;
    CHECK(!AdventureCodec::decode(appStyle("radius", 5), g_a, err));
    CHECK_EQ(err, "waypoints[0].radius");
    CHECK(!AdventureCodec::decode("\x01", g_a, err));
    CHECK_EQ(err, "cbor");
    CHECK(!AdventureCodec::decode(std::string(40000, '\0'), g_a, err));
    CHECK_EQ(err, "tooLarge");

    auto withTitle = [](const std::string &title) {
        CborWriter w;
        w.map(2);
        w.key("title");
        w.text(title);
        w.key("waypoints");
        w.array(1);
        w.map(2);
        w.key("lat");
        w.real(50);
        w.key("lon");
        w.real(7);
        return w.data();
    };
    CHECK(AdventureCodec::decode(withTitle("Fête à Noël €"), g_a, err));
    CHECK(!AdventureCodec::decode(withTitle("Smiley 😀"), g_a, err)); // nicht im Zeichenvorrat
    CHECK_EQ(err, "title");
    CHECK(!AdventureCodec::decode(withTitle(std::string(80, 'x')), g_a, err));
    CHECK_EQ(err, "title");

    CborWriter none; // keine Wegpunkte
    none.map(1);
    none.key("waypoints");
    none.array(0);
    CHECK(!AdventureCodec::decode(none.data(), g_a, err));
    CHECK_EQ(err, "waypoints");

    CborWriter badSchema;
    badSchema.map(1);
    badSchema.key("schema");
    badSchema.uint(2);
    CHECK(!AdventureCodec::decode(badSchema.data(), g_a, err));
    CHECK_EQ(err, "schema");
}
