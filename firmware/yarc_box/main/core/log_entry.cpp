/**
 * @file    log_entry.cpp
 * @brief   Protokolleintrag und Ringpuffer, siehe log_entry.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "log_entry.hpp"

#include <cmath>

namespace yarc {

namespace {

/** Grad → Grad × 10⁷, gerundet. */
int32_t e7(double deg) { return static_cast<int32_t>(std::lround(deg * 1e7)); }

/** Gemeinsame Felder füllen. */
void common(LogEntry &e, UtcTime utc, int sats, float hdop, int vsysMv, bool simulated)
{
    e.utc = utc > 0 ? static_cast<uint32_t>(utc) : 0;
    e.satellites = static_cast<uint8_t>(sats < 0 ? 0 : sats > 255 ? 255 : sats);
    const long h = std::lround(hdop * 10);
    e.hdop10 = static_cast<uint8_t>(h < 0 ? 0 : h > 255 ? 255 : h);
    e.vsysMv = static_cast<uint16_t>(vsysMv < 0 ? 0 : vsysMv > 65535 ? 65535 : vsysMv);
    if (simulated) e.flags |= kLogSimulated;
}

} // namespace

LogEntry LogEntry::fromResult(const EvalResult &r, const GeoPoint &p, UtcTime utc, int sats, float hdop, int vsysMv,
                              bool simulated)
{
    LogEntry e;
    common(e, utc, sats, hdop, vsysMv, simulated);
    e.lat1e7 = e7(p.lat);
    e.lon1e7 = e7(p.lon);
    e.flags |= kLogHasPos;
    e.waypoint = r.waypoint;
    e.distanceM = r.distanceM < 0 ? 0 : static_cast<uint32_t>(std::lround(r.distanceM));
    e.attemptsLeft = r.attemptsLeft < 0 ? 0xFF : static_cast<uint8_t>(r.attemptsLeft > 254 ? 254 : r.attemptsLeft);
    if (r.lockedNow) e.flags |= kLogLockedNow;
    switch (r.outcome) {
    case Outcome::Distance: e.result = r.counted ? LogResult::Counted : LogResult::NotCounted; break;
    case Outcome::Reached: e.result = LogResult::Reached; break;
    case Outcome::Finished: e.result = LogResult::Finished; break;
    case Outcome::TooEarly: e.result = LogResult::TooEarly; break;
    case Outcome::TooLate: e.result = LogResult::TooLate; break;
    case Outcome::Locked:
    case Outcome::AlreadyFinished:
    case Outcome::NoAdventure: e.result = LogResult::Locked; break;
    }
    return e;
}

LogEntry LogEntry::gpsFailure(bool noFix, uint8_t waypoint, UtcTime utc, int sats, float hdop, int vsysMv,
                              bool simulated)
{
    LogEntry e;
    common(e, utc, sats, hdop, vsysMv, simulated);
    e.waypoint = waypoint;
    e.result = noFix ? LogResult::NoGps : LogResult::BadGps;
    return e;
}

const char *toString(LogResult r)
{
    switch (r) {
    case LogResult::Counted: return "gezählt";
    case LogResult::NotCounted: return "nicht gezählt";
    case LogResult::Reached: return "erreicht";
    case LogResult::Finished: return "geschafft";
    case LogResult::TooEarly: return "zu früh";
    case LogResult::TooLate: return "zu spät";
    case LogResult::NoGps: return "kein GPS";
    case LogResult::BadGps: return "GPS ungenau";
    case LogResult::Locked: return "gesperrt";
    }
    return "?";
}

void LogRing::restore(int head, int count)
{
    if (head < 0 || head >= kCapacity || count < 0 || count > kCapacity) {
        clear(); // beschädigter Kopf: lieber leer als falsch
        return;
    }
    head_ = head;
    count_ = count;
}

int LogRing::push()
{
    if (count_ < kCapacity) return (head_ + count_++) % kCapacity;
    const int slot = head_; // voll: ältesten überschreiben
    head_ = (head_ + 1) % kCapacity;
    return slot;
}

int LogRing::slotOf(int index) const
{
    if (index < 0 || index >= count_) return -1;
    return (head_ + index) % kCapacity;
}

} // namespace yarc
