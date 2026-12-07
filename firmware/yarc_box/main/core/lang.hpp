/**
 * @file    lang.hpp
 * @brief   Sprachen der Box (gleiche Reihenfolge wie `enum Lang` in der App).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once
#include <cstdint>

namespace yarc {

/** Sprache für Texte. Der Wert ist der Spaltenindex in kBoxTexts. */
enum class Lang : uint8_t { De, En, Fr, It, Es, Count };

} // namespace yarc
