/**
 * @file    debouncer.hpp
 * @brief   Entprellung eines Tasters per Abtastung (ohne Hardware-Bezug).
 * @layer   hal (reine Logik, auch auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once
#include <cstdint>

namespace yarc {

/**
 * @brief Entprellt ein abgetastetes Signal: Ein neuer Pegel gilt erst, wenn er
 *        kDebounceMs lang stabil war.
 *
 * Thread: nicht thread-sicher, gehört genau einem Abtaster.
 */
class Debouncer {
public:
    static constexpr uint32_t kDebounceMs = 30; ///< Prellzeit des Haupttasters (gemessen < 10 ms)

    /** @param initial Pegel beim Start (true = gedrückt) */
    explicit Debouncer(bool initial = false) : raw_(initial), stable_(initial) {}

    /**
     * @brief Neuen Abtastwert verarbeiten.
     * @param pressed Rohpegel (true = gedrückt)
     * @param nowMs   aktuelle Zeit in ms
     * @return true, wenn sich der entprellte Zustand gerade geändert hat
     */
    bool update(bool pressed, uint32_t nowMs)
    {
        if (pressed != raw_) { // Pegelwechsel: Prellzeit neu starten
            raw_ = pressed;
            changedMs_ = nowMs;
        }
        if (raw_ != stable_ && nowMs - changedMs_ >= kDebounceMs) {
            stable_ = raw_;
            return true;
        }
        return false;
    }

    /** @brief Entprellter Zustand (true = gedrückt). */
    bool pressed() const { return stable_; }

private:
    bool raw_;              ///< letzter Rohpegel
    bool stable_;           ///< entprellter Pegel
    uint32_t changedMs_ = 0; ///< Zeit des letzten Rohpegel-Wechsels
};

} // namespace yarc
