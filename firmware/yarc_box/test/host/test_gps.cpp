/**
 * @file    test_gps.cpp
 * @brief   Tests für NMEA-Auswertung und Messung mit Mittelung.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include <string>

#include "gps_measurement.hpp"
#include "mini_test.hpp"
#include "nmea_parser.hpp"

using namespace yarc;

namespace {

/** Satz mit richtiger Prüfsumme und CRLF bauen. */
std::string sentence(const std::string &body)
{
    uint8_t cs = 0;
    for (char c : body) cs ^= static_cast<uint8_t>(c);
    char hex[4];
    std::snprintf(hex, sizeof hex, "%02X", cs);
    return "$" + body + "*" + hex + "\r\n";
}

/** Text füttern. @return Anzahl fertiger GGA-Sätze */
int feed(NmeaParser &p, const std::string &s)
{
    int n = 0;
    for (char c : s) n += p.feed(c);
    return n;
}

GpsFix goodFix(double lat, UtcTime t)
{
    GpsFix f;
    f.valid = true;
    f.pos = {lat, 7.0};
    f.hasTime = true;
    f.time = t;
    f.satellites = 8;
    f.hdop = 1.1f;
    f.fix3d = true;
    return f;
}

} // namespace

TEST(nmea_full_second)
{
    NmeaParser p;
    // Reihenfolge wie beim NEO-6M: RMC, GGA, GSA
    std::string s = sentence("GPRMC,130000.00,A,5056.47800,N,00657.49800,E,0.1,,241226,,,A") +
                    sentence("GPGGA,130000.00,5056.47800,N,00657.49800,E,1,08,1.10,55.0,M,47.0,M,,") +
                    sentence("GPGSA,A,3,01,02,03,04,05,06,07,08,,,,,2.0,1.1,1.6");
    CHECK_EQ(feed(p, s), 1);
    const GpsFix &f = p.fix();
    CHECK(f.valid);
    CHECK_NEAR(f.pos.lat, 50.9413, 1e-6);
    CHECK_NEAR(f.pos.lon, 6.9583, 1e-6);
    CHECK_EQ(static_cast<int>(f.satellites), 8);
    CHECK_NEAR(f.hdop, 1.1, 1e-6);
    CHECK(f.hasTime);
    CHECK_EQ(f.time, toUtc({2026, 12, 24, 13, 0, 0}));
    CHECK(f.fix3d); // GSA nach GGA: gilt für den Fix dieser Sekunde mit
    CHECK_EQ(p.sentences(), 3u);
}

TEST(nmea_south_west_and_talker)
{
    NmeaParser p;
    feed(p, sentence("GNGGA,000001,3352.12800,S,15112.54000,W,1,05,2.0,10,M,0,M,,"));
    CHECK_NEAR(p.fix().pos.lat, -33.868800, 1e-6);
    CHECK_NEAR(p.fix().pos.lon, -151.209000, 1e-6);
}

TEST(nmea_no_fix_and_errors)
{
    NmeaParser p;
    // Kaltstart: GGA ohne Position, RMC mit Status V
    feed(p, sentence("GPRMC,,V,,,,,,,,,,N") + sentence("GPGGA,,,,,,0,00,99.99,,,,,,"));
    CHECK(!p.fix().valid);
    CHECK(!p.fix().hasTime);
    CHECK_EQ(static_cast<int>(p.fix().satellites), 0);
    // Falsche Prüfsumme, Müll ohne '$', abgeschnittener Satz vor neuem '$'
    std::string bad = sentence("GPGGA,130000,5056.478,N,00657.498,E,1,08,1.1,55,M,47,M,,");
    bad[bad.size() - 3] = bad[bad.size() - 3] == '0' ? '1' : '0';
    CHECK_EQ(feed(p, bad), 0);
    CHECK_EQ(p.checksumErrors(), 1u);
    CHECK_EQ(feed(p, "rauschen\r\n$GPGGA,1234" + sentence("GPGGA,130000,5056.478,N,00657.498,E,1,08,1.1,55,M,47,M,,")), 1);
    CHECK(p.fix().valid);
}

TEST(measurement_averages_five)
{
    GpsMeasurement m;
    GpsQuality q;
    m.start(1000, GpsMeasurement::kTimeoutMs, q);
    GpsFix none; // noch kein Fix
    CHECK(m.onFix(none, 2000) == GpsMeasurement::State::Searching);
    GpsFix weak = goodFix(50, 100);
    weak.satellites = 4; // zu wenige
    CHECK(m.onFix(weak, 3000) == GpsMeasurement::State::Searching);
    for (int i = 0; i < 4; i++) CHECK(m.onFix(goodFix(50 + i * 0.0001, 100 + i), 4000 + i * 1000) == GpsMeasurement::State::Averaging);
    // Ausreißer mit schlechtem HDOP wird übergangen
    GpsFix noisy = goodFix(51, 104);
    noisy.hdop = 5;
    CHECK(m.onFix(noisy, 8000) == GpsMeasurement::State::Averaging);
    CHECK(m.onFix(goodFix(50.0004, 105), 9000) == GpsMeasurement::State::Done);
    CHECK_NEAR(m.position().lat, 50.0002, 1e-9);
    CHECK_EQ(m.time(), 105);
    CHECK_EQ(m.samples(), 5);
}

TEST(measurement_timeouts)
{
    GpsQuality q;
    GpsMeasurement m;
    m.start(0, 30000, q);
    CHECK_EQ(m.secondsLeft(0), 30);
    CHECK(m.onTick(29999) == GpsMeasurement::State::Searching);
    CHECK(m.onTick(30000) == GpsMeasurement::State::NoFix);
    // Fix gesehen, aber zu ungenau
    m.start(0, 30000, q);
    GpsFix weak = goodFix(50, 1);
    weak.hdop = 3.0f;
    m.onFix(weak, 1000);
    CHECK(m.onTick(30000) == GpsMeasurement::State::BadFix);
    CHECK_EQ(m.secondsLeft(31000), 0);
    // Zeitgrenze beim Mitteln: Mittelwert aus dem, was da ist
    m.start(0, 30000, q);
    m.onFix(goodFix(50, 1), 1000);
    m.onFix(goodFix(50.0002, 2), 2000);
    CHECK(m.onTick(30000) == GpsMeasurement::State::Done);
    CHECK_NEAR(m.position().lat, 50.0001, 1e-9);
    // Ohne Uhrzeit taugt ein Fix nicht (Zeitfenster)
    m.start(0, 30000, q);
    GpsFix noTime = goodFix(50, 1);
    noTime.hasTime = false;
    CHECK(m.onFix(noTime, 1000) == GpsMeasurement::State::Searching);
    // Überlauf des ms-Zählers
    m.start(0xFFFFFF00u, 30000, q);
    CHECK(m.onTick(0x00000100u) == GpsMeasurement::State::Searching);
}
