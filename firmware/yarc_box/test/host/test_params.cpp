/**
 * @file    test_params.cpp
 * @brief   Tests für Parameter ↔ CBOR (getConfig/setConfig).
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include <cstring>
#include <string>

#include "mini_test.hpp"
#include "params_codec.hpp"

using namespace yarc;

TEST(params_write_all_keys)
{
    Params p;
    CborWriter w;
    w.map(ParamsCodec::kKeys);
    ParamsCodec::write(w, p);
    const CborReader r(w.data());
    CHECK(r.valid());
    CHECK_EQ(r.size(), static_cast<size_t>(ParamsCodec::kKeys));
    CHECK_EQ(r.find("servoClosedUs").asInt(), 1000);
    CHECK_NEAR(r.find("maxHdop").asReal(), 2.5, 1e-9);
    CHECK_EQ(std::string(r.find("volume").asText()), "loud");
    CHECK_EQ(std::string(r.find("language").asText()), "de");
    CHECK(r.find("led").asBool());
    CHECK_EQ(std::string(r.find("bleName").asText("x")), "");
    CHECK(!r.find("gpsSim").asBool(true)); // Standard: echtes GPS
}

TEST(params_gps_sim)
{
    Params p;
    CborWriter w;
    w.map(1);
    w.key("gpsSim");
    w.boolean(true);
    std::string err;
    CHECK(ParamsCodec::apply(CborReader(w.data()), p, err));
    CHECK(p.gpsSimulated);
}

TEST(params_apply_subset)
{
    Params p;
    CborWriter w;
    w.map(5);
    w.key("brightness");
    w.uint(200);
    w.key("language");
    w.text("fr");
    w.key("volume");
    w.text("quiet");
    w.key("maxHdop");
    w.real(1.5);
    w.key("bleName");
    w.text("Schatz 1");
    std::string err;
    CHECK(ParamsCodec::apply(CborReader(w.data()), p, err));
    CHECK_EQ(static_cast<int>(p.brightness), 200);
    CHECK(p.boxLanguage == Lang::Fr);
    CHECK(p.volume == Volume::Quiet);
    CHECK_NEAR(p.maxHdop, 1.5, 1e-6);
    CHECK_EQ(std::string(p.bleName), "Schatz 1");
    CHECK_EQ(p.servoClosedUs, 1000); // nicht genannt: unverändert
}

TEST(params_apply_rejects_all_or_nothing)
{
    auto tryOne = [](auto fill, const char *badKey) {
        Params p;
        p.brightness = 10;
        CborWriter w;
        w.map(2);
        w.key("brightness");
        w.uint(99); // gültig, darf trotzdem nicht übernommen werden
        fill(w);
        std::string err;
        const bool ok = ParamsCodec::apply(CborReader(w.data()), p, err);
        return !ok && p.brightness == 10 && err == badKey;
    };
    CHECK(tryOne([](CborWriter &w) { w.key("servoOpenUs"); w.uint(3000); }, "servoOpenUs"));
    CHECK(tryOne([](CborWriter &w) { w.key("minSatellites"); w.uint(2); }, "minSatellites"));
    CHECK(tryOne([](CborWriter &w) { w.key("maxHdop"); w.real(0.5); }, "maxHdop"));
    CHECK(tryOne([](CborWriter &w) { w.key("autoOffS"); w.uint(5); }, "autoOffS"));
    CHECK(tryOne([](CborWriter &w) { w.key("volume"); w.text("laut"); }, "volume"));
    CHECK(tryOne([](CborWriter &w) { w.key("led"); w.uint(1); }, "led"));
    CHECK(tryOne([](CborWriter &w) { w.key("gpsSim"); w.text("ja"); }, "gpsSim"));
    CHECK(tryOne([](CborWriter &w) { w.key("language"); w.text("nl"); }, "language"));
    CHECK(tryOne([](CborWriter &w) { w.key("bleName"); w.text("Viel zu langer Name"); }, "bleName"));
    CHECK(tryOne([](CborWriter &w) { w.key("bleName"); w.text("Bär"); }, "bleName"));
    CHECK(tryOne([](CborWriter &w) { w.key("gibtsNicht"); w.uint(1); }, "gibtsNicht"));
    CHECK(tryOne([](CborWriter &w) { w.key("servoOpenUs"); w.uint(1000); }, "servoOpenUs")); // = zu
    Params p;
    std::string err;
    CHECK(!ParamsCodec::apply(CborReader(std::string("\x01")), p, err)); // keine Map
}
