/**
 * @file    test_main.cpp
 * @brief   Startet alle Mac-Tests der Spiellogik und meldet das Ergebnis.
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "mini_test.hpp"

int main()
{
    int failedCases = 0;
    for (const auto &c : minitest::cases()) {
        const int before = minitest::failures();
        c.fn();
        const bool ok = minitest::failures() == before;
        if (!ok) failedCases++;
        std::printf("%s %s\n", ok ? "ok    " : "FEHLER", c.name);
    }
    std::printf("\n%zu Tests, %d fehlgeschlagen\n", minitest::cases().size(), failedCases);
    return failedCases == 0 ? 0 : 1;
}
