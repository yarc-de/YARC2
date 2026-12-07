/*
 * YARC 2.0 – Pinbelegung der Platine (ESP32-S3-WROOM-1-N16R8)
 * Quelle: docs/Konzept.md, Abschnitt 5, und Schaltplan YARC2.0/.
 * Alle Tests verwenden ausschließlich diese Definitionen.
 */
#pragma once
#include "driver/gpio.h"

/* Bedienung */
#define PIN_BOOT_BTN      GPIO_NUM_0    /* BOOT-Taster SW2, aktiv LOW (zur Laufzeit als Eingabe nutzbar) */
#define PIN_MAIN_BTN      GPIO_NUM_16   /* Haupttaster-Erkennung, aktiv LOW, Pull-up */
#define PIN_BTN_LED       GPIO_NUM_21   /* LED-Ring des Haupttasters, über N-FET */
#define PIN_PIEZO         GPIO_NUM_14   /* Piezo, PWM über N-FET */

/* Stromversorgung */
#define PIN_POWER_HOLD    GPIO_NUM_15   /* Selbsthaltung, HIGH = Gerät bleibt an */
#define PIN_VSYS_ADC      GPIO_NUM_1    /* Akku-/Systemspannung, Teiler 1M/1M */
#define PIN_VBUS_ADC      GPIO_NUM_2    /* USB erkannt, Teiler 100k/47k */

/* OLED SH1106 (I2C) */
#define PIN_I2C_SDA       GPIO_NUM_8    /* 4,7k Pull-up auf der Platine */
#define PIN_I2C_SCL       GPIO_NUM_9    /* 4,7k Pull-up auf der Platine */

/* Servo */
#define PIN_SERVO_PWM     GPIO_NUM_12   /* 50 Hz; nie HIGH, solange 5 V aus ist */
#define PIN_SERVO_EN      GPIO_NUM_13   /* 5-V-Boost Enable, Pull-down */

/* GPS (UART1) */
#define PIN_GPS_TX        GPIO_NUM_17   /* ESP TX -> GPS RX */
#define PIN_GPS_RX        GPIO_NUM_18   /* GPS TX -> ESP RX */
#define PIN_GPS_PPS       GPIO_NUM_10   /* optional */
