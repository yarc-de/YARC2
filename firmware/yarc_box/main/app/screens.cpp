/**
 * @file    screens.cpp
 * @brief   Bildschirme der Box, siehe screens.hpp.
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "screens.hpp"

#include <cstdio>

#include "gps_measurement.hpp"
#include "main_button.hpp"
#include "text_catalog.hpp"

namespace yarc {

namespace {
// Raster der großen Schrift: 4 Zeilen à 16 px
constexpr int kRow0 = 0, kRow1 = 16, kRow2 = 32, kRow3 = 48;
// Kleine Schrift: Kopfzeile, Trennlinie bei y 9, darunter 6 Zeilen à 8 px
constexpr int kSmallTop = 11;
constexpr int kSmallLine = 8;
} // namespace

void Screens::line(int y, TextId id)
{
    d_.textCentered(y, TextCatalog::raw(id, lang_), Font::Large);
}

void Screens::splash(const char *version)
{
    char buf[32];
    d_.clear();
    d_.textCentered(kRow1, "YARC 2.0", Font::Large);
    std::snprintf(buf, sizeof(buf), "Firmware %s", version);
    d_.textCentered(kRow3 + 4, buf);
    d_.flush();
}

void Screens::service(const ServiceInfo &s)
{
    char buf[40];
    d_.clear();

    // Kopfzeile: Version links, Spannung bzw. „USB“ rechts (25 Zeichen)
    std::snprintf(buf, sizeof(buf), "YARC %s", s.version);
    d_.text(0, 0, buf);
    if (s.battery == BatteryLevel::Usb) std::snprintf(buf, sizeof(buf), "USB");
    else std::snprintf(buf, sizeof(buf), "%d.%02dV", s.vsysMv / 1000, (s.vsysMv % 1000) / 10);
    d_.text(Display::kWidth - d_.textWidth(buf), 0, buf);
    d_.separator(9);

    int y = kSmallTop;
    auto row = [&](const char *t) { d_.text(0, y, t); y += kSmallLine; };

    std::snprintf(buf, sizeof(buf), "Strom: %s", toString(s.battery));
    row(buf);
    std::snprintf(buf, sizeof(buf), "Start: %s", toString(s.resetReason));
    row(buf);
    if (s.autoOffS < 0) std::snprintf(buf, sizeof(buf), "Auto-Aus -  ");
    else std::snprintf(buf, sizeof(buf), "Auto-Aus %2d s", s.autoOffS);
    d_.text(0, y, buf);
    std::snprintf(buf, sizeof(buf), "Lauf %lu:%02lu",
                  static_cast<unsigned long>(s.uptimeS / 60), static_cast<unsigned long>(s.uptimeS % 60));
    d_.text(Display::kWidth - d_.textWidth(buf), y, buf);
    y += kSmallLine;
    std::snprintf(buf, sizeof(buf), "Taster %lu  BOOT %lu",
                  static_cast<unsigned long>(s.shortPresses), static_cast<unsigned long>(s.bootPresses));
    row(buf);
    std::snprintf(buf, sizeof(buf), "Sprache: %s", TextCatalog::raw(TextId::Language, lang_));
    row(buf);
    std::snprintf(buf, sizeof(buf), "> %s", s.lastEvent);
    row(buf);
    d_.flush();
}

void Screens::holdToPowerOff(uint32_t heldMs)
{
    d_.clear();
    const bool reached = heldMs >= MainButton::kLongMs;
    line(kRow0 + 2, reached ? TextId::ReleaseToOff1 : TextId::HoldToOff1);
    line(kRow1 + 4, reached ? TextId::ReleaseToOff2 : TextId::HoldToOff2);
    d_.progressBar(14, kRow3, 100, 12, static_cast<int>(heldMs * 1000 / MainButton::kLongMs));
    d_.flush();
}

void Screens::poweringOff(ShutdownReason reason)
{
    d_.clear();
    switch (reason) {
    case ShutdownReason::Button:
        line(kRow1 + 8, TextId::Off); // Grund ist offensichtlich
        break;
    case ShutdownReason::Timeout:
        line(kRow1, TextId::Off);
        line(kRow2 + 4, TextId::IdleOff);
        break;
    case ShutdownReason::StepDone:
        line(kRow1 + 8, TextId::Off);
        break;
    case ShutdownReason::BatteryEmpty:
        line(kRow0 + 4, TextId::Off);
        line(kRow1 + 12, TextId::BatteryEmpty);
        line(kRow2 + 12, TextId::ChargeUsb);
        break;
    }
    d_.flush();
}

void Screens::resetMenu(int choice)
{
    static constexpr TextId kItems[] = {TextId::ResetOwner, TextId::ResetAll, TextId::ResetCancel};
    if (choice < 0 || choice > 2) choice = 2;
    char buf[16];
    d_.clear();
    // Stelle im Menü (1/3) klein oben rechts, die Auswahl groß in der Mitte
    std::snprintf(buf, sizeof buf, "%d/3", choice + 1);
    d_.text(Display::kWidth - d_.textWidth(buf), 0, buf);
    line(kRow1 - 2, kItems[choice]);
    // Bedienhinweise in kleiner Schrift
    d_.textCentered(kRow3 - 2, TextCatalog::raw(TextId::MenuNext, lang_));
    d_.textCentered(kRow3 + 7, TextCatalog::raw(TextId::MenuOk, lang_));
    d_.flush();
}

void Screens::title(const char *title)
{
    d_.clear();
    d_.textCentered(kRow0, "YARC 2.0", Font::Large);
    const DisplayLines l = GameTexts::wrap(title);
    for (int i = 0; i < l.count && i < 3; i++) d_.textCentered(kRow1 + i * 16, l.line[i].c_str(), Font::Large);
    d_.flush();
}

void Screens::lines(const DisplayLines &src)
{
    // Zu lange Zeilen umbrechen, dann höchstens 4 Zeilen zeigen.
    DisplayLines l;
    for (int i = 0; i < src.count; i++) l.add(GameTexts::wrap(src.line[i]));
    const int n = l.count < 4 ? l.count : 4;
    const int top = (Display::kHeight - n * 16) / 2; // senkrecht zentriert
    d_.clear();
    for (int i = 0; i < n; i++) d_.textCentered(top + i * 16, l.line[i].c_str(), Font::Large);
    d_.flush();
}

void Screens::rescue(const char *digits, int pending)
{
    char buf[24];
    d_.clear();
    line(kRow0, TextId::RescueCode);
    std::snprintf(buf, sizeof buf, "%s_", digits); // Unterstrich = nächste Stelle
    d_.textCentered(kRow1 + 4, buf, Font::Large);
    // Drücke der Ziffer in Arbeit als Striche, damit man mitzählen kann
    if (pending > 0) {
        int n = 0;
        for (int i = 0; i < pending && n < static_cast<int>(sizeof buf) - 2; i++) {
            buf[n++] = '|';
            buf[n++] = ' ';
        }
        buf[n] = '\0';
        d_.textCentered(kRow3, buf, Font::Large);
    }
    d_.flush();
}

void Screens::bleWaiting(const char *name, bool hasOwner, int secondsLeft)
{
    char buf[24];
    d_.clear();
    line(kRow0, TextId::BleOn);
    d_.textCentered(kRow1, name, Font::Large);
    if (!hasOwner) line(kRow2, TextId::NoOwner);
    std::snprintf(buf, sizeof buf, "%d s", secondsLeft);
    d_.textCentered(kRow3 + 4, buf);
    d_.flush();
}

void Screens::blePin(uint32_t pin)
{
    char buf[12];
    d_.clear();
    line(kRow0, TextId::BleOn);
    std::snprintf(buf, sizeof buf, "%06lu", static_cast<unsigned long>(pin));
    // PIN als Platzhalter-Text („PIN {0}“) in der Box-Sprache, groß und mittig
    d_.textCentered(kRow2 - 4, TextCatalog::get(TextId::Pin, lang_, {buf}).c_str(), Font::Large);
    d_.flush();
}

void Screens::bleConnected(const char *name, bool simulation)
{
    d_.clear();
    if (simulation) {
        d_.textCentered(0, TextCatalog::raw(TextId::Simulation, lang_));
        d_.separator(9);
    }
    line(kRow1 - 4 + (simulation ? 4 : 0), TextId::Connected);
    d_.textCentered(kRow2 + 4 + (simulation ? 4 : 0), name, Font::Large);
    d_.flush();
}

void Screens::simResult(const DisplayLines &src)
{
    DisplayLines l;
    for (int i = 0; i < src.count; i++) l.add(GameTexts::wrap(src.line[i]));
    d_.clear();
    d_.textCentered(0, TextCatalog::raw(TextId::Simulation, lang_)); // Kopfzeile, kleine Schrift
    d_.separator(9);
    const int n = l.count < 3 ? l.count : 3; // unter der Kopfzeile passen 3 Zeilen
    for (int i = 0; i < n; i++) d_.textCentered(12 + i * 17, l.line[i].c_str(), Font::Large);
    d_.flush();
}

void Screens::searching(Lang lang, int sats, float hdop, int samples, int secondsLeft, bool simulated)
{
    char buf[32];
    d_.clear();
    d_.textCentered(kRow0, TextCatalog::raw(TextId::Searching1, lang), Font::Large);
    d_.textCentered(kRow1, TextCatalog::raw(TextId::Searching2, lang), Font::Large);
    // Stand in kleiner Schrift (Zahlen sprachunabhängig)
    if (sats > 0) std::snprintf(buf, sizeof buf, "Sat %d  HDOP %.1f", sats, static_cast<double>(hdop));
    else std::snprintf(buf, sizeof buf, "Sat -");
    d_.text(0, kRow2 + 4, buf);
    if (simulated) d_.text(Display::kWidth - d_.textWidth("SIM"), kRow2 + 4, "SIM");
    if (samples > 0) {
        d_.progressBar(14, kRow3 + 2, 100, 10, samples * 1000 / GpsMeasurement::kSamples);
    } else {
        std::snprintf(buf, sizeof buf, "%d:%02d", secondsLeft / 60, secondsLeft % 60);
        d_.textCentered(kRow3 + 4, buf);
    }
    d_.flush();
}

} // namespace yarc
