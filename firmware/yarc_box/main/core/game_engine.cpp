/**
 * @file    game_engine.cpp
 * @brief   Spielregeln der YARC-Box, siehe game_engine.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "game_engine.hpp"

#include <algorithm>
#include <climits>
#include <string>

namespace yarc {

void GameEngine::setState(const GameState &s)
{
    state_ = s;
    // Spielstand passt nicht zum Abenteuer (z. B. Abenteuer getauscht, Daten
    // beschädigt): lieber von vorn als auf einen fremden Wegpunkt zeigen.
    if (!adv_.empty() && state_.waypoint >= adv_.count) restart();
}

int GameEngine::attemptsLeftFor(const GameState &s) const
{
    bool limited = false;
    int left = INT_MAX;
    const uint16_t wpMax = adv_.waypoints[s.waypoint].maxAttempts;
    if (wpMax > 0) {
        limited = true;
        left = wpMax - s.attemptsWaypoint;
    }
    const uint16_t totalMax = adv_.settings.maxAttemptsTotal;
    if (totalMax > 0) {
        limited = true;
        left = std::min(left, totalMax - s.attemptsTotal); // die knappere Grenze gilt
    }
    if (!limited) return -1;
    return std::max(left, 0);
}

int GameEngine::attemptsLeft() const
{
    if (adv_.empty()) return -1;
    return attemptsLeftFor(state_);
}

Phase GameEngine::phase() const
{
    if (adv_.empty()) return Phase::Empty;
    if (state_.finished) return Phase::Finished;
    if (attemptsLeft() == 0) return Phase::Locked;
    return Phase::Ready;
}

EvalResult GameEngine::evaluate(const GeoPoint &pos, UtcTime now, EvalMode mode)
{
    EvalResult r;
    if (adv_.empty()) return r; // NoAdventure
    if (state_.ownerOpened) mode = EvalMode::Preview; // Besitzer hat geöffnet: nichts zählt

    // Auf einer Kopie rechnen. Preview verwirft sie am Ende.
    GameState s = state_;
    r.waypoint = s.waypoint;
    const Waypoint &wp = adv_.waypoints[s.waypoint];

    if (s.finished) {
        r.outcome = Outcome::AlreadyFinished;
        return r;
    }
    if (attemptsLeftFor(s) == 0) {
        r.outcome = Outcome::Locked;
        r.attemptsLeft = 0;
        return r;
    }

    const double d = GeoMath::distanceM(pos, wp.target);
    r.distanceM = d;

    // Zeitfenster: zu spät zählt nie, egal wo man steht.
    if (wp.hasWindow && now > wp.window.to) {
        r.outcome = Outcome::TooLate;
        r.attemptsLeft = attemptsLeftFor(s);
        return r;
    }
    const bool early = wp.hasWindow && now < wp.window.from;
    if (early && d <= wp.radiusM) {
        r.outcome = Outcome::TooEarly; // richtiger Ort, falsche Zeit: kein Versuch
        r.attemptsLeft = attemptsLeftFor(s);
        return r;
    }

    // Gültiger Versuch – außer bei erneutem Drücken an derselben Stelle.
    const bool repeat = mode != EvalMode::Play ||
                        (s.hasLast && GeoMath::distanceM(pos, s.lastCounted) <= kRepeatRadiusM);
    if (!repeat) {
        s.attemptsWaypoint++;
        s.attemptsTotal++;
        s.hasLast = true;
        s.lastCounted = pos;
        r.counted = true;
    }

    if (d <= wp.radiusM) {
        if (adv_.isLast(s.waypoint)) {
            s.finished = true;
            s.hasLast = false;
            r.outcome = Outcome::Finished;
            r.openBox = mode != EvalMode::Preview;
        } else {
            // Nächster Wegpunkt: Versuche des Wegpunkts und letzte Position neu,
            // die Gesamtzahl bleibt.
            s.waypoint++;
            s.attemptsWaypoint = 0;
            s.hasLast = false;
            r.outcome = Outcome::Reached;
            r.continueNext = adv_.settings.autoNext && mode != EvalMode::Preview;
        }
        r.attemptsLeft = s.finished ? -1 : attemptsLeftFor(s);
    } else {
        r.outcome = Outcome::Distance;
        r.window = !wp.hasWindow ? WindowHint::None : early ? WindowHint::From : WindowHint::Until;
        r.attemptsLeft = attemptsLeftFor(s);
        r.lockedNow = r.counted && r.attemptsLeft == 0;
    }

    if (mode != EvalMode::Preview) {
        r.stateChanged = r.counted || r.outcome == Outcome::Reached || r.outcome == Outcome::Finished;
        state_ = s;
    } else {
        r.counted = false; // Vorschau: nichts verbraucht
        r.lockedNow = false;
    }
    return r;
}

std::string normalizeCode(std::string_view s)
{
    std::string out;
    for (const char c : s) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        char u = (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
        if (u == 'O') u = '0'; // Verwechslung O/0 auf Zetteln
        out += u;
    }
    return out;
}

bool GameEngine::applyRescueCode(std::string_view code)
{
    if (adv_.empty()) return false;
    const std::string_view rc = adv_.settings.rescueCode.view();
    if (rc.empty() || normalizeCode(code) != normalizeCode(rc)) return false;
    resetAttempts();
    return true;
}

void GameEngine::resetAttempts()
{
    state_.attemptsWaypoint = 0;
    state_.attemptsTotal = 0;
    state_.hasLast = false;
}

void GameEngine::restart()
{
    const bool started = state_.started; // Startbild nicht noch einmal
    state_ = GameState{};
    state_.started = started;
}

} // namespace yarc
