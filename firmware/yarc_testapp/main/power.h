#pragma once

/** POWER_HOLD übernehmen (vom Bootloader-Hook schon HIGH) und Reset-Grund protokollieren. */
void power_init(void);

/** Reset-Grund als kurzer Text (für Anzeige/Log). */
const char *power_reset_reason_str(void);

/** Systemspannung SYS_SW in mV (IO1, Teiler 1M/1M). Am Akku = Akkuspannung, am USB ~4,7 V. */
int power_vsys_mv(void);

/** USB-Spannung VBUS in mV (IO2, Teiler 100k/47k). < 1000 = kein USB. */
int power_vbus_mv(void);
