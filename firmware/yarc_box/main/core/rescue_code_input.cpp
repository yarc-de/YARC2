/**
 * @file    rescue_code_input.cpp
 * @brief   Eingabe des Rettungscodes, siehe rescue_code_input.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "rescue_code_input.hpp"

#include <string>

namespace yarc {

void RescueCodeInput::onPress(uint32_t nowMs)
{
    if (presses_ < 10) presses_++; // mehr als 10 Drücke bleiben „0“
    lastPressMs_ = nowMs;
}

bool RescueCodeInput::onTick(uint32_t nowMs)
{
    // Vorzeichenbehaftete Differenz: robust gegen Überlauf des ms-Zählers
    if (presses_ > 0 && static_cast<int32_t>(nowMs - lastPressMs_) >= static_cast<int32_t>(kDigitPauseMs)) {
        commit();
        return true;
    }
    return false;
}

FixedString<RescueCodeInput::kMaxDigits + 1> RescueCodeInput::onLongPress()
{
    commit();
    const FixedString<kMaxDigits + 1> code = digits_;
    reset();
    return code;
}

void RescueCodeInput::reset()
{
    digits_.assign("");
    presses_ = 0;
}

void RescueCodeInput::commit()
{
    if (presses_ == 0) return;
    if (static_cast<int>(digits_.size()) < kMaxDigits) {
        std::string s(digits_.view());
        s += static_cast<char>('0' + presses_ % 10); // 10 Drücke = „0“
        digits_.assign(s);
    }
    presses_ = 0;
}

} // namespace yarc
