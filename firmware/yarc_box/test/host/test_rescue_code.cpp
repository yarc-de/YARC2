/**
 * @file    test_rescue_code.cpp
 * @brief   Tests der Rettungscode-Eingabe per Tastendruck.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "mini_test.hpp"
#include "rescue_code_input.hpp"

using namespace yarc;

namespace {
/** n Drücke im Abstand von 300 ms ab t, gibt die Zeit des letzten zurück. */
uint32_t presses(RescueCodeInput &in, int n, uint32_t t)
{
    for (int i = 0; i < n; i++) in.onPress(t + i * 300);
    return t + (n - 1) * 300;
}
} // namespace

TEST(rescue_digits_by_presses)
{
    RescueCodeInput in;
    uint32_t t = presses(in, 3, 1000);
    CHECK_EQ(in.pending(), 3);
    CHECK(!in.onTick(t + 1499)); // Pause noch nicht vorbei
    CHECK(in.onTick(t + 1500));
    CHECK_EQ(std::string(in.digits()), "3");
    t = presses(in, 10, t + 2000); // 10 Drücke = 0
    CHECK(in.onTick(t + 1600));
    t = presses(in, 12, t + 2000); // mehr als 10 bleibt 0
    CHECK(in.onTick(t + 1600));
    CHECK_EQ(std::string(in.digits()), "300");
    CHECK(!in.onTick(t + 5000)); // nichts offen
}

TEST(rescue_long_press_finishes)
{
    RescueCodeInput in;
    uint32_t t = presses(in, 1, 0);
    in.onTick(t + 1500);
    presses(in, 7, t + 2000);
    // Langer Druck vor Ablauf der Pause übernimmt die offene Ziffer
    CHECK_EQ(std::string(in.onLongPress().view()), "17");
    CHECK_EQ(std::string(in.digits()), "");
    CHECK_EQ(in.pending(), 0);
    CHECK_EQ(std::string(in.onLongPress().view()), ""); // leere Eingabe
}

TEST(rescue_max_digits_and_wraparound)
{
    RescueCodeInput in;
    uint32_t t = 0xFFFFF000u; // ms-Zähler kurz vor dem Überlauf
    for (int d = 0; d < 10; d++) {
        t = presses(in, 1, t);
        CHECK(in.onTick(t + 1500));
        t += 2000;
    }
    CHECK_EQ(std::string(in.digits()), "11111111"); // höchstens 8 Ziffern
}
