/**
 * @file    rescue_code_input.hpp
 * @brief   Eingabe des Rettungscodes mit dem Haupttaster (Firmware-Konzept 3.4).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Eine Ziffer = Anzahl kurzer Drücke (10 Drücke = „0“). Nach 1,5 s Pause gilt
 * die Ziffer als fertig. Ein langer Druck schließt die Eingabe ab.
 * Die Zeit kommt als Parameter, damit die Klasse ohne Zeitgeber testbar ist.
 */
#pragma once
#include <cstdint>

#include "fixed_string.hpp"

namespace yarc {

class RescueCodeInput {
public:
    /** Pause nach dem letzten Druck, nach der die Ziffer fertig ist. */
    static constexpr uint32_t kDigitPauseMs = 1500;
    /** Höchstzahl der Ziffern. Mehr werden ignoriert. */
    static constexpr int kMaxDigits = 8;

    /** @brief Kurzer Druck: zählt die aktuelle Ziffer hoch (höchstens 10 = „0“). */
    void onPress(uint32_t nowMs);

    /**
     * @brief Regelmäßig aufrufen (Tick). Schließt die Ziffer nach der Pause ab.
     * @return true, wenn gerade eine Ziffer fertig wurde (Display neu zeichnen)
     */
    bool onTick(uint32_t nowMs);

    /**
     * @brief Langer Druck: offene Ziffer übernehmen und die Eingabe beenden.
     * @return eingegebene Ziffern (kann leer sein). Danach ist die Eingabe zurückgesetzt.
     */
    FixedString<kMaxDigits + 1> onLongPress();

    /** @brief Fertige Ziffern bisher (für das Display). */
    const char *digits() const { return digits_.c_str(); }

    /** @brief Drücke der Ziffer, die gerade eingegeben wird (0 = keine). */
    int pending() const { return presses_; }

    /** @brief Eingabe verwerfen. */
    void reset();

private:
    /** Offene Ziffer an digits_ anhängen. */
    void commit();

    FixedString<kMaxDigits + 1> digits_;
    int presses_ = 0;
    uint32_t lastPressMs_ = 0;
};

} // namespace yarc
