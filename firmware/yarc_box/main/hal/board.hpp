/**
 * @file    board.hpp
 * @brief   Pinbelegung der Platine YARC 2.0 Rev 1 (ESP32-S3-WROOM-1-N16R8).
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Quelle: docs/Konzept.md Abschnitt 5 und Schaltplan. Alle HAL-Klassen
 * verwenden ausschließlich diese Definitionen. Der Bootloader-Hook
 * (bootloader_components/power_hold) kennt POWER_HOLD zusätzlich als Zahl.
 */
#pragma once
#include "driver/gpio.h"

namespace yarc::board {

// ── Bedienung ───────────────────────────────────────────────────────────────
constexpr gpio_num_t kBootButton = GPIO_NUM_0;  ///< BOOT-Taster SW2, aktiv LOW. Strapping-Pin!
constexpr gpio_num_t kMainButton = GPIO_NUM_16; ///< Haupttaster-Erkennung J3, aktiv LOW, Pull-up
constexpr gpio_num_t kButtonLed  = GPIO_NUM_21; ///< LED-Ring des Haupttasters, über N-FET
constexpr gpio_num_t kPiezo      = GPIO_NUM_14; ///< Piezo BZ1, PWM über N-FET

// ── Stromversorgung ─────────────────────────────────────────────────────────
constexpr gpio_num_t kPowerHold = GPIO_NUM_15; ///< Selbsthaltung, HIGH = Gerät bleibt an
constexpr gpio_num_t kVsysAdc   = GPIO_NUM_1;  ///< SYS_SW über Teiler 1M/1M (ADC1 Kanal 0)
constexpr gpio_num_t kVbusAdc   = GPIO_NUM_2;  ///< VBUS über Teiler 100k/47k (ADC1 Kanal 1)

// ── OLED SH1106 (I²C) ───────────────────────────────────────────────────────
constexpr gpio_num_t kI2cSda = GPIO_NUM_8; ///< 4,7k Pull-up auf der Platine
constexpr gpio_num_t kI2cScl = GPIO_NUM_9; ///< 4,7k Pull-up auf der Platine

// ── Servo ───────────────────────────────────────────────────────────────────
constexpr gpio_num_t kServoPwm = GPIO_NUM_12; ///< 50 Hz. Nie HIGH, solange 5 V aus ist
constexpr gpio_num_t kServoEn  = GPIO_NUM_13; ///< Enable des 5-V-Boosts U6, Pull-down

// ── GPS (UART1) ─────────────────────────────────────────────────────────────
constexpr gpio_num_t kGpsTx  = GPIO_NUM_17; ///< ESP TX → GPS RX
constexpr gpio_num_t kGpsRx  = GPIO_NUM_18; ///< GPS TX → ESP RX
constexpr gpio_num_t kGpsPps = GPIO_NUM_10; ///< PPS, optional

} // namespace yarc::board
