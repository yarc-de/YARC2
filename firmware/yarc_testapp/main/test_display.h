#pragma once
#include "esp_err.h"

/** I2C-Bus und Display einrichten (wartet, bis ein Display gefunden wird). */
esp_err_t display_setup(void);

/** Test 1: Prüfbilder. Kehrt bei langem BOOT-Druck ins Menü zurück. */
void test_display_run(void);

/** Wie ein Reset: I2C-Peripherie löschen, neu anlegen, Display komplett neu
 *  initialisieren. Für die Rückkehr ins Menü nach Tests mit Störungen. */
esp_err_t display_restart(void);
