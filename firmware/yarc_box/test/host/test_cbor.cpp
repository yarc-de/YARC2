/**
 * @file    test_cbor.cpp
 * @brief   Tests für CBOR schreiben/lesen, mit Beispielen aus RFC 8949 Anhang A.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include <string>

#include "cbor.hpp"
#include "mini_test.hpp"

using namespace yarc;

namespace {
/** Bytes als Hex-Text für Vergleiche. */
std::string hex(const std::string &s)
{
    static const char *d = "0123456789abcdef";
    std::string o;
    for (unsigned char c : s) {
        o += d[c >> 4];
        o += d[c & 15];
    }
    return o;
}
std::string unhex(const std::string &h)
{
    std::string o;
    for (size_t i = 0; i + 1 < h.size(); i += 2) o += static_cast<char>(std::stoi(h.substr(i, 2), nullptr, 16));
    return o;
}
} // namespace

TEST(cbor_write_rfc_examples)
{
    auto one = [](auto fn) {
        CborWriter w;
        fn(w);
        return hex(w.data());
    };
    CHECK_EQ(one([](CborWriter &w) { w.uint(0); }), "00");
    CHECK_EQ(one([](CborWriter &w) { w.uint(23); }), "17");
    CHECK_EQ(one([](CborWriter &w) { w.uint(24); }), "1818");
    CHECK_EQ(one([](CborWriter &w) { w.uint(1000); }), "1903e8");
    CHECK_EQ(one([](CborWriter &w) { w.uint(1000000); }), "1a000f4240");
    CHECK_EQ(one([](CborWriter &w) { w.uint(1000000000000); }), "1b000000e8d4a51000");
    CHECK_EQ(one([](CborWriter &w) { w.sint(-1); }), "20");
    CHECK_EQ(one([](CborWriter &w) { w.sint(-1000); }), "3903e7");
    CHECK_EQ(one([](CborWriter &w) { w.real(1.1); }), "fb3ff199999999999a");
    CHECK_EQ(one([](CborWriter &w) { w.boolean(true); }), "f5");
    CHECK_EQ(one([](CborWriter &w) { w.null(); }), "f6");
    CHECK_EQ(one([](CborWriter &w) { w.text("IETF"); }), "6449455446");
    CHECK_EQ(one([](CborWriter &w) { w.text("ü"); }), "62c3bc");
    CHECK_EQ(one([](CborWriter &w) { w.bytes("\x01\x02\x03\x04", 4); }), "4401020304");
    // {"a": 1, "b": [2, 3]}
    CHECK_EQ(one([](CborWriter &w) {
                 w.map(2);
                 w.key("a");
                 w.uint(1);
                 w.key("b");
                 w.array(2);
                 w.uint(2);
                 w.uint(3);
             }),
             "a26161016162820203");
}

TEST(cbor_read_values)
{
    CHECK_EQ(CborReader(unhex("1903e8")).asInt(), 1000);
    CHECK_EQ(CborReader(unhex("3903e7")).asInt(), -1000);
    CHECK_NEAR(CborReader(unhex("fb3ff199999999999a")).asReal(), 1.1, 1e-15);
    CHECK_NEAR(CborReader(unhex("f93c00")).asReal(), 1.0, 0);        // Half 1.0
    CHECK_NEAR(CborReader(unhex("f9c400")).asReal(), -4.0, 0);       // Half -4.0
    CHECK_NEAR(CborReader(unhex("f90001")).asReal(), 5.960464477539063e-8, 1e-20); // kleinste Half
    CHECK_NEAR(CborReader(unhex("fa47c35000")).asReal(), 100000.0, 0); // Single
    CHECK_NEAR(CborReader(unhex("1903e8")).asReal(), 1000.0, 0);     // Ganzzahl als Kommazahl
    CHECK(CborReader(unhex("f5")).asBool());
    CHECK(CborReader(unhex("f6")).isNull());
    CHECK_EQ(std::string(CborReader(unhex("62c3bc")).asText()), "ü");
    CHECK_EQ(CborReader(unhex("4401020304")).asBytes().size(), 4u);
}

TEST(cbor_read_maps_and_arrays)
{
    // {"id": 17, "cmd": "lock", "mode": "restart", "list": [1, -2, 3.5]}
    CborWriter w;
    w.map(4);
    w.key("id");
    w.uint(17);
    w.key("cmd");
    w.text("lock");
    w.key("mode");
    w.text("restart");
    w.key("list");
    w.array(3);
    w.uint(1);
    w.sint(-2);
    w.real(3.5);
    const CborReader r(w.data());
    CHECK(r.type() == CborType::Map);
    CHECK_EQ(r.size(), 4u);
    CHECK_EQ(r.find("id").asInt(), 17);
    CHECK_EQ(std::string(r.find("cmd").asText()), "lock");
    CHECK_EQ(std::string(r.find("mode").asText()), "restart");
    CHECK(!r.find("fehlt").valid());
    CHECK_EQ(r.find("fehlt").asInt(42), 42); // Ersatzwert
    const CborReader list = r.find("list");
    CHECK_EQ(list.size(), 3u);
    CHECK_EQ(list.at(1).asInt(), -2);
    CHECK_NEAR(list.at(2).asReal(), 3.5, 0);
    CHECK(!list.at(3).valid());
    CborReader k, v;
    CHECK(r.entry(1, k, v));
    CHECK_EQ(std::string(k.asText()), "cmd");
    CHECK_EQ(r.encodedSize(), w.data().size());
}

TEST(cbor_rejects_broken_data)
{
    CHECK(!CborReader(unhex("")).valid());
    CHECK(!CborReader(unhex("19")).valid());          // Kopf abgeschnitten
    CHECK(!CborReader(unhex("6449")).valid());        // Text kürzer als angegeben
    CHECK(!CborReader(unhex("a2616101")).valid());    // Map mit fehlendem Paar
    CHECK(!CborReader(unhex("9f01ff")).valid());      // unbestimmte Länge: nicht unterstützt
    CHECK(!CborReader(unhex("c11a514b67b0")).valid()); // Tag: nicht unterstützt
    CHECK(!CborReader(unhex("9bffffffffffffffff")).valid()); // riesige Länge
    // tiefe Verschachtelung begrenzt
    CHECK(!CborReader(std::string(40, '\x81') + "\x01").valid());
    CHECK(CborReader(std::string(10, '\x81') + "\x01").valid());
}
