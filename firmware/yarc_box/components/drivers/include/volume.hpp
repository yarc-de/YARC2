/**
 * @file    volume.hpp
 * @brief   Lautstärke des Piezos (Parameter, Firmware-Konzept 6.5).
 * @layer   drivers (nur Header, ohne ESP-IDF, auch auf dem Mac nutzbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Eigene Datei, weil zwei Schichten sie brauchen: der Buzzer (hal) und die
 * Parameter (core). Wie utf8.hpp liegt sie deshalb ganz unten.
 */
#pragma once
#include <cstdint>

namespace yarc {

/** Lautstärke der Töne. Werte nicht ändern (gespeichert im NVS). */
enum class Volume : uint8_t { Off, Quiet, Loud };

} // namespace yarc
