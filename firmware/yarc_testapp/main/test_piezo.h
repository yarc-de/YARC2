#pragma once

/** Test 4: Piezo BZ1 an IO14 – Testtöne, Sweep, Lautstärke, Bedientöne. */
void test_piezo_run(void);

/** Einzelton für Rückmeldungen aus anderen Tests (blockiert ms). */
void piezo_beep(int hz, int ms);
