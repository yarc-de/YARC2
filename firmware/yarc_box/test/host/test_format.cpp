/**
 * @file    test_format.cpp
 * @brief   Tests für Entfernungsstufen, Zahlen- und Zeitformat (gleiche Werte wie die App).
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "distance_format.hpp"
#include "mini_test.hpp"
#include "test_support.hpp"
#include "time_format.hpp"

using namespace yarc;

namespace {
std::string fmt(double m, Units u, Lang l, bool yards = false) { return DistanceFormat::format(m, u, l, yards).value; }
} // namespace

TEST(metric_tiers)
{
    CHECK_EQ(fmt(0, Units::Metric, Lang::De), "0 m");
    CHECK_EQ(fmt(49.4, Units::Metric, Lang::De), "49 m");
    CHECK_EQ(fmt(49.5, Units::Metric, Lang::De), "50 m");
    CHECK_EQ(fmt(999.4, Units::Metric, Lang::De), "999 m");
    CHECK_EQ(fmt(1000, Units::Metric, Lang::De), "1,0 km");
    CHECK_EQ(fmt(1450, Units::Metric, Lang::De), "1,5 km"); // 14,5 → aufwärts
    CHECK_EQ(fmt(1999, Units::Metric, Lang::En), "2.0 km");
    CHECK_EQ(fmt(2000, Units::Metric, Lang::De), "2 km");
    CHECK_EQ(fmt(12450, Units::Metric, Lang::De), "12 km");
    CHECK_EQ(fmt(1234567, Units::Metric, Lang::De), "1.235 km");
    CHECK(!DistanceFormat::format(999, Units::Metric, Lang::De).approx);
    CHECK(DistanceFormat::format(1000, Units::Metric, Lang::De).approx);
}

TEST(imperial_tiers)
{
    CHECK_EQ(fmt(100, Units::Imperial, Lang::En), "328 ft");
    CHECK_EQ(fmt(960, Units::Imperial, Lang::En), "3,150 ft");
    CHECK_EQ(fmt(960, Units::Imperial, Lang::En, true), "1,050 yd");
    CHECK_EQ(fmt(0.6 * 1609.344, Units::Imperial, Lang::En), "0.6 mi");
    CHECK_EQ(fmt(1.25 * 1609.344, Units::Imperial, Lang::En), "1 mi");
    CHECK_EQ(fmt(7.7 * 1609.344, Units::Imperial, Lang::En), "8 mi");
}

TEST(number_separators)
{
    CHECK_EQ(DistanceFormat::formatNumber(1234.5, 1, Lang::De), "1.234,5");
    CHECK_EQ(DistanceFormat::formatNumber(1234.5, 1, Lang::En), "1,234.5");
    CHECK_EQ(DistanceFormat::formatNumber(1234567, 0, Lang::Fr), "1\xC2\xA0" "234\xC2\xA0" "567");
    CHECK_EQ(DistanceFormat::formatNumber(123, 0, Lang::It), "123");
    CHECK_EQ(DistanceFormat::formatNumber(0.05, 1, Lang::Es), "0,1");
}

TEST(distance_sentences)
{
    auto s = [](double m, Lang l) { return DistanceFormat::sentence(DistanceFormat::format(m, Units::Metric, l), l); };
    CHECK_EQ(s(350, Lang::De), "Noch 350 m");
    CHECK_EQ(s(12400, Lang::De), "Noch ca. 12 km");
    CHECK_EQ(s(1240, Lang::En), "About 1.2 km");
    CHECK_EQ(s(350, Lang::En), "350 m to go");
    CHECK(DistanceFormat::isNear(499));
    CHECK(!DistanceFormat::isNear(500));
}

TEST(when_formats)
{
    Settings de; // Deutsch: 24 h, T.M.
    Settings en;
    en.language = Lang::En; // 12 h, M/T
    const UtcTime t = test::xmas(14, 0);
    CHECK_EQ(TimeFormat::formatWhen(t, 60, test::xmas(9, 0), de), "14:00 Uhr");
    CHECK_EQ(TimeFormat::formatWhen(t, 60, test::xmas(9, 0) - 86400, de), "24.12. 14:00");
    CHECK_EQ(TimeFormat::formatWhen(t, 60, test::xmas(9, 0), en), "2:00 PM");
    CHECK_EQ(TimeFormat::formatWhen(t, 60, test::xmas(9, 0) - 86400, en), "12/24 2:00PM");
    Settings fr;
    fr.language = Lang::Fr;
    CHECK_EQ(TimeFormat::formatWhen(t, 60, test::xmas(9, 0), fr), "14:00");
    Settings ymd = de;
    ymd.hasDateFmt = true;
    ymd.dateFmt = DateFmt::Ymd;
    CHECK_EQ(TimeFormat::formatWhen(t, 60, 0, ymd), "12-24 14:00");
    // Mitternacht im 12-h-Format
    CHECK_EQ(TimeFormat::formatWhen(test::xmas(0, 5), 60, test::xmas(9, 0), en), "12:05 AM");
    // „heute“ gilt in der Ortszeit der Planung: 23:30 UTC am 24. ist dort schon der 25.
    const UtcTime late = toUtc({2026, 12, 24, 23, 30, 0});
    CHECK_EQ(TimeFormat::formatWhen(late, 60, test::xmas(9, 0), de), "25.12. 00:30");
}
