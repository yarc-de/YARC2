/**
 * @file    gps_measurement.cpp
 * @brief   Messung mit Mittelung, siehe gps_measurement.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "gps_measurement.hpp"

namespace yarc {

void GpsMeasurement::start(uint32_t nowMs, uint32_t timeoutMs, const GpsQuality &quality)
{
    state_ = State::Searching;
    quality_ = quality;
    startMs_ = nowMs;
    timeoutMs_ = timeoutMs;
    sawFix_ = false;
    n_ = 0;
    lastSats_ = 0;
    lastHdop_ = 99.9f;
}

GpsMeasurement::State GpsMeasurement::onFix(const GpsFix &fix, uint32_t nowMs)
{
    if (!running()) return state_;
    lastSats_ = fix.satellites;
    lastHdop_ = fix.hdop;
    if (fix.valid) sawFix_ = true;
    if (quality_.good(fix)) {
        // Gute Position sammeln. Schlechte Fixes zwischendurch werden übergangen,
        // die Messung bleibt beim Mitteln.
        samples_[n_++] = fix.pos;
        time_ = fix.time;
        state_ = State::Averaging;
        if (n_ >= kSamples) {
            finish();
            return state_;
        }
    }
    return onTick(nowMs);
}

GpsMeasurement::State GpsMeasurement::onTick(uint32_t nowMs)
{
    if (!running()) return state_;
    if (nowMs - startMs_ >= timeoutMs_) {
        // Zeitgrenze: Mit mindestens einer guten Position wird trotzdem gemessen.
        if (n_ > 0) finish();
        else state_ = sawFix_ ? State::BadFix : State::NoFix;
    }
    return state_;
}

int GpsMeasurement::secondsLeft(uint32_t nowMs) const
{
    const uint32_t used = nowMs - startMs_;
    return used >= timeoutMs_ ? 0 : static_cast<int>((timeoutMs_ - used + 999) / 1000);
}

void GpsMeasurement::finish()
{
    result_ = GeoMath::average(samples_, n_);
    state_ = State::Done;
}

} // namespace yarc
