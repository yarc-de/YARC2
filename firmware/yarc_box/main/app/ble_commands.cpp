/**
 * @file    ble_commands.cpp
 * @brief   Bluetooth-Teil des BoxControllers: Ein-/Ausschalten, Bildschirme,
 *          Befehle der App (BLE-Protokoll.md Abschnitt 3, Teil 5a).
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Eigene Datei, gehört aber zur Klasse BoxController: Befehle steuern den
 * Ablauf (Verriegeln, Öffnen) und laufen deshalb im Ablauf-Task. Das ist der
 * „CommandHandler“ aus der Architektur (Abschnitt 2.9).
 */
#include <algorithm>
#include <cmath>

#include "adventure_codec.hpp"
#include "distance_format.hpp"
#include "adventure_id.hpp"
#include "game_texts.hpp"
#include "box_controller.hpp"
#include "cbor.hpp"
#include "log_entry.hpp"
#include "params_codec.hpp"
#include "text_catalog.hpp"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace yarc {

namespace {
constexpr const char *TAG = "ble_cmd";

const char *toProto(Phase p)
{
    switch (p) {
    case Phase::Empty: return "empty";
    case Phase::Ready: return "ready";
    case Phase::Locked: return "locked";
    case Phase::Finished: return "finished";
    }
    return "?";
}

const char *toProto(BatteryLevel b)
{
    switch (b) {
    case BatteryLevel::Usb: return "usb";
    case BatteryLevel::Normal: return "normal";
    case BatteryLevel::Low: return "low";
    case BatteryLevel::NoLock: return "noLock";
    case BatteryLevel::Empty: return "empty";
    }
    return "?";
}

/** Antwort {"id":…, "ok":false, "err":…}. */
std::string error(int id, const char *err)
{
    CborWriter w;
    w.map(3);
    w.key("id");
    w.sint(id);
    w.key("ok");
    w.boolean(false);
    w.key("err");
    w.text(err);
    return w.data();
}

/** Antwort {"id":…, "ok":true}. */
std::string ok(int id)
{
    CborWriter w;
    w.map(2);
    w.key("id");
    w.sint(id);
    w.key("ok");
    w.boolean(true);
    return w.data();
}
} // namespace

bool BoxController::bleConnected() const { return p_.ble.state() == BleState::Connected; }

UtcTime BoxController::clockNow() const
{
    return clockOffset_ == 0 ? 0 : clockOffset_ + static_cast<int64_t>(nowMs() / 1000);
}

void BoxController::startBle()
{
    bleStarted_ = true;
    bleSinceMs_ = nowMs();
    p_.ble.enable();
    p_.led.setPattern(LedPattern::BlinkFast);
    ESP_LOGI(TAG, "Bluetooth an (%s), %s", p_.ble.name(), p_.ble.hasOwner() ? "mit Besitzer" : "ohne Besitzer");
    enter(Screen::BleWaiting);
}

void BoxController::stopBle()
{
    p_.ble.disable();
    p_.led.setPattern(LedPattern::Off);
    ESP_LOGI(TAG, "Bluetooth aus");
    enterGame();
    // Nicht von selbst messen: Die Box liegt vielleicht schon im Versteck.
    if (screen_ == Screen::Idle) screen_ = Screen::Result;
}

void BoxController::writeStatus(CborWriter &w)
{
    // 8 Paare, siehe BLE-Protokoll 3 („status“)
    const GameState &s = engine_.state();
    w.key("phase");
    w.text(toProto(engine_.phase()));
    w.key("waypoint");
    w.uint(s.waypoint);
    w.key("attemptsWaypoint");
    w.uint(s.attemptsWaypoint);
    w.key("attemptsTotal");
    w.uint(s.attemptsTotal);
    w.key("attemptsLeft");
    w.sint(engine_.attemptsLeft());
    w.key("ownerOpened");
    w.boolean(s.ownerOpened);
    w.key("simulation");
    w.boolean(simActive_);
    w.key("lock");
    w.text(!p_.lock.known() ? "unknown" : p_.lock.isLocked() ? "locked" : "open");
}

void BoxController::publishStatus()
{
    if (!bleConnected()) return;
    CborWriter w;
    w.map(9);
    w.key("ev");
    w.text("status");
    writeStatus(w);
    p_.ble.send(w.data());
}

void BoxController::sendEvent(const char *ev)
{
    if (!bleConnected()) return;
    CborWriter w;
    w.map(1);
    w.key("ev");
    w.text(ev);
    p_.ble.send(w.data());
}

void BoxController::sendGpsEvent()
{
    if (!bleConnected()) return;
    const GpsFix f = p_.gps.latest();
    CborWriter w;
    w.map(9);
    w.key("ev");
    w.text("gps");
    w.key("valid");
    w.boolean(f.valid);
    w.key("lat");
    w.real(f.valid ? f.pos.lat : 0);
    w.key("lon");
    w.real(f.valid ? f.pos.lon : 0);
    w.key("sats");
    w.uint(f.satellites);
    w.key("hdop");
    w.real(static_cast<double>(f.hdop));
    w.key("fix3d");
    w.boolean(f.fix3d);
    w.key("utc");
    w.sint(f.hasTime ? f.time : 0);
    w.key("simulated");
    w.boolean(p_.gps.simulated());
    p_.ble.send(w.data());
}

bool BoxController::installAdventure(const std::string &cbor, std::string &error)
{
    static Adventure staging; // ca. 9,5 KB, nicht auf den Stack (siehe Adventure::clear)
    if (!AdventureCodec::decode(cbor, staging, error)) return false;
    if (!p_.advStore.save(cbor)) {
        error = "storage";
        return false;
    }
    // Aktivieren: gleiches Objekt, neuer Inhalt. Die Engine hält einen Verweis darauf.
    adventure_ = staging;
    adventureId_ = AdventureId::of(adventure_);
    engine_.setState(GameState{}); // Wegpunkt 1, keine Versuche, Startbild mit Titel beim nächsten Einschalten
    savedState_ = GameState{};
    savedState_.waypoint = 0xFF; // erzwingt das Speichern in persist()
    persist();
    p_.log.clear(); // neues Abenteuer, neues Protokoll (Firmware-Konzept 6.6)
    p_.simScript.reset();
    ESP_LOGI(TAG, "Neues Abenteuer „%s“, %d Wegpunkte, Kennung %08lx", adventure_.title.c_str(),
             adventure_.count, static_cast<unsigned long>(adventureId_));
    return true;
}

void BoxController::simTrigger()
{
    // Zeit: simulierte Zeit aus der App, sonst die gestellte Uhr, sonst die (simulierte) GPS-Zeit
    const UtcTime now = simUtc_ ? simUtc_ : clockNow() ? clockNow() : p_.gps.simTime();
    lastPos_ = simPos_;
    lastTime_ = now;
    // „nur anzeigen“ ändert nichts, „mit Spielstand“ schaltet weiter, zählt aber keine Versuche
    const EvalResult r = engine_.evaluate(simPos_, now, simPlay_ ? EvalMode::Free : EvalMode::Preview);
    logResult(r, true);
    if (r.stateChanged) persist();
    shown_ = GameTexts::result(engine_, r, now, params_.yards);
    switch (r.outcome) {
    case Outcome::Distance: p_.buzzer.play(DistanceFormat::isNear(r.distanceM) ? Sound::Near : Sound::Far); break;
    case Outcome::Reached: p_.buzzer.play(Sound::Reached); break;
    case Outcome::Finished: p_.buzzer.play(Sound::Fanfare); break;
    case Outcome::TooEarly:
    case Outcome::TooLate:
    case Outcome::Locked: p_.buzzer.play(Sound::Error); break;
    default: break;
    }
    enter(Screen::SimResult);
    if (r.openBox) openLock(); // „mit Spielstand“: am Ende öffnet der Servo (6.7)

    // Ergebnis an die App, mit den Display-Zeilen
    CborWriter w;
    w.map(8);
    w.key("ev");
    w.text("result");
    w.key("outcome");
    switch (r.outcome) {
    case Outcome::NoAdventure: w.text("noAdventure"); break;
    case Outcome::AlreadyFinished: w.text("alreadyFinished"); break;
    case Outcome::Locked: w.text("locked"); break;
    case Outcome::TooLate: w.text("tooLate"); break;
    case Outcome::TooEarly: w.text("tooEarly"); break;
    case Outcome::Distance: w.text("distance"); break;
    case Outcome::Reached: w.text("reached"); break;
    case Outcome::Finished: w.text("finished"); break;
    }
    w.key("waypoint");
    w.uint(r.waypoint);
    w.key("distanceM");
    w.real(r.distanceM < 0 ? -1 : std::round(r.distanceM * 10) / 10);
    w.key("counted");
    w.boolean(r.counted);
    w.key("attemptsLeft");
    w.sint(r.attemptsLeft);
    w.key("openBox");
    w.boolean(r.openBox);
    w.key("lines");
    w.array(static_cast<size_t>(shown_.count));
    for (int i = 0; i < shown_.count; i++) w.text(shown_.line[i]);
    p_.ble.send(w.data());
}

void BoxController::endServoLive()
{
    p_.servo.endLive(); // 5 V aus, 400 ms warten
    afterServo();       // Display komplett neu (Rev 1)
    enterGame();        // zurück zu „Verbunden“
}

void BoxController::handleBleRequest()
{
    std::string req;
    if (!p_.ble.takeRequest(req)) return;
    const CborReader r(req);
    const int id = static_cast<int>(r.find("id").asInt(-1));
    const std::string_view cmd = r.find("cmd").asText();
    if (!r.valid() || id < 0 || cmd.empty()) {
        p_.ble.send(error(id < 0 ? 0 : id, "badArgs"), id < 0 ? 0 : id);
        return;
    }
    ESP_LOGI(TAG, "Anfrage %d: %.*s", id, static_cast<int>(cmd.size()), cmd.data());
    p_.power.activity();

    if (cmd == "info") {
        const Adventure &a = engine_.adventure();
        CborWriter w;
        w.map(13);
        w.key("id");
        w.sint(id);
        w.key("ok");
        w.boolean(true);
        w.key("proto");
        w.uint(kProtocolVersion);
        w.key("fw");
        w.text(esp_app_get_description()->version);
        w.key("schema");
        w.uint(1); // Abenteuer-Schema (App: adventureSchema)
        w.key("name");
        w.text(p_.ble.name());
        w.key("mac");
        w.text(p_.ble.mac());
        w.key("battery");
        w.text(toProto(p_.power.batteryLevel()));
        w.key("vsysMv");
        w.uint(static_cast<uint64_t>(p_.power.vsysMv()));
        w.key("lock");
        w.text(!p_.lock.known() ? "unknown" : p_.lock.isLocked() ? "locked" : "open");
        w.key("game");
        w.map(8);
        writeStatus(w);
        w.key("adventure");
        if (a.empty()) {
            w.null();
        } else {
            w.map(3);
            w.key("id");
            w.uint(AdventureId::of(a));
            w.key("title");
            w.text(a.title.view());
            w.key("waypoints");
            w.uint(a.count);
        }
        w.key("logCount");
        w.uint(static_cast<uint64_t>(p_.log.count()));
        p_.ble.send(w.data(), id);
        return;
    }
    if (cmd == "status") {
        CborWriter w;
        w.map(10);
        w.key("id");
        w.sint(id);
        w.key("ok");
        w.boolean(true);
        writeStatus(w);
        p_.ble.send(w.data(), id);
        return;
    }
    if (cmd == "setTime") {
        const int64_t utc = r.find("utc").asInt(0);
        if (utc < 1700000000) { // vor Ende 2023: sicher falsch
            p_.ble.send(error(id, "badArgs"), id);
            return;
        }
        clockOffset_ = utc - static_cast<int64_t>(nowMs() / 1000);
        p_.ble.send(ok(id), id);
        return;
    }
    if (cmd == "open") {
        engine_.setOwnerOpened(true);
        persist();
        openLock(); // blockiert ca. 1 s, danach Display neu
        p_.ble.send(ok(id), id);
        enterGame(); // bleibt bei „Verbunden“
        publishStatus();
        return;
    }
    if (cmd == "lock") {
        const std::string_view mode = r.find("mode").asText("continue");
        if (mode != "continue" && mode != "restart") {
            p_.ble.send(error(id, "badArgs"), id);
            return;
        }
        if (!p_.power.canLock()) {
            p_.ble.send(error(id, "lowBattery"), id);
            return;
        }
        lockMode_ = mode == "restart" ? LockMode::Restart : LockMode::Continue;
        p_.ble.send(ok(id), id); // Fortschritt als Ereignisse „countdown“, „locked“
        startLockCountdown();
        return;
    }
    if (cmd == "cancelLock") {
        if (screen_ == Screen::LockCountdown) {
            sendEvent("lockCancelled");
            enterGame();
        }
        p_.ble.send(ok(id), id);
        return;
    }
    if (cmd == "getConfig") {
        CborWriter w;
        w.map(2 + ParamsCodec::kKeys);
        w.key("id");
        w.sint(id);
        w.key("ok");
        w.boolean(true);
        ParamsCodec::write(w, params_);
        p_.ble.send(w.data(), id);
        return;
    }
    if (cmd == "setConfig") {
        // {"values": {…}}: Teilmenge der Parameter (BLE-Protokoll 4). Alles oder nichts.
        std::string bad;
        if (!ParamsCodec::apply(r.find("values"), params_, bad)) {
            CborWriter w;
            w.map(4);
            w.key("id");
            w.sint(id);
            w.key("ok");
            w.boolean(false);
            w.key("err");
            w.text("badArgs");
            w.key("detail");
            w.text(bad);
            p_.ble.send(w.data(), id);
            return;
        }
        if (!p_.storage.saveParams(params_)) {
            p_.ble.send(error(id, "storage"), id);
            return;
        }
        applyParams();
        CborWriter w;
        w.map(2 + ParamsCodec::kKeys);
        w.key("id");
        w.sint(id);
        w.key("ok");
        w.boolean(true);
        ParamsCodec::write(w, params_);
        p_.ble.send(w.data(), id);
        enterGame(); // neu zeichnen (Sprache, Drehung, Helligkeit)
        return;
    }
    if (cmd == "logRead") {
        const int total = p_.log.count();
        int from = static_cast<int>(r.find("from").asInt(0));
        int count = static_cast<int>(r.find("count").asInt(50));
        if (from < 0) from = 0;
        if (count < 0 || count > 50) count = 50; // höchstens 50 × 32 Byte je Anfrage
        if (from > total) from = total;
        if (from + count > total) count = total - from;
        std::string entries;
        entries.reserve(static_cast<size_t>(count) * sizeof(LogEntry));
        for (int i = 0; i < count; i++) {
            LogEntry e;
            if (!p_.log.read(from + i, e)) break;
            entries.append(reinterpret_cast<const char *>(&e), sizeof e);
        }
        CborWriter w;
        w.map(6);
        w.key("id");
        w.sint(id);
        w.key("ok");
        w.boolean(true);
        w.key("total");
        w.uint(static_cast<uint64_t>(total));
        w.key("from");
        w.uint(static_cast<uint64_t>(from));
        w.key("count");
        w.uint(entries.size() / sizeof(LogEntry));
        w.key("entries");
        w.bytes(entries.data(), entries.size());
        p_.ble.send(w.data(), id);
        return;
    }
    if (cmd == "logClear") {
        p_.log.clear();
        p_.ble.send(ok(id), id);
        return;
    }
    if (cmd == "gpsTest") {
        gpsTest_ = r.find("on").asBool(true);
        if (gpsTest_ && p_.gps.simulated()) p_.gps.simRestartAcquisition(); // Suche wie bei einer Messung
        p_.ble.send(ok(id), id);
        return;
    }
    if (cmd == "test") {
        const std::string_view what = r.find("what").asText();
        if (what == "buzzer") {
            p_.buzzer.play(Sound::Fanfare);
        } else if (what == "led") {
            p_.led.setPattern(LedPattern::BlinkFast);
            ledTestUntilMs_ = nowMs() + kLedTestMs;
        } else if (what == "display") {
            // Alle Pixel einmal an, dann wieder „Verbunden“
            p_.display.clear();
            p_.display.progressBar(0, 0, Display::kWidth, Display::kHeight, 1000);
            p_.display.flush();
            vTaskDelay(pdMS_TO_TICKS(1500));
            redraw();
        } else {
            p_.ble.send(error(id, "badArgs"), id);
            return;
        }
        p_.ble.send(ok(id), id);
        return;
    }
    if (cmd == "servoMove") {
        const int64_t us = r.find("us").asInt(-1);
        if (us < Servo::kMinUs || us > Servo::kMaxUs) {
            p_.ble.send(error(id, "badArgs"), id);
            return;
        }
        if (!p_.servo.live()) {
            // „Servo einstellen“ zeichnen, solange der Boost noch aus ist (Rev 1)
            DisplayLines l;
            l.add(TextCatalog::get(TextId::ServoAdjust, params_.boxLanguage));
            screens_.lines(l);
            screen_ = Screen::ServoAdjust;
            screenSinceMs_ = nowMs();
            p_.servo.beginLive(static_cast<uint16_t>(us));
        } else {
            p_.servo.setLive(static_cast<uint16_t>(us));
        }
        servoLiveMs_ = nowMs();
        p_.ble.send(ok(id), id);
        return;
    }
    if (cmd == "servoSave") {
        const std::string_view which = r.find("which").asText();
        const int64_t us = r.find("us").asInt(-1);
        if ((which != "closed" && which != "open") || us < Servo::kMinUs || us > Servo::kMaxUs) {
            p_.ble.send(error(id, "badArgs"), id);
            return;
        }
        Params p = params_;
        (which == "closed" ? p.servoClosedUs : p.servoOpenUs) = static_cast<uint16_t>(us);
        if (p.servoClosedUs == p.servoOpenUs) {
            p_.ble.send(error(id, "badArgs"), id);
            return;
        }
        params_ = p;
        if (!p_.storage.saveParams(params_)) {
            p_.ble.send(error(id, "storage"), id);
            return;
        }
        servoLiveMs_ = nowMs();
        p_.ble.send(ok(id), id);
        return;
    }
    if (cmd == "servoEnd") {
        p_.ble.send(ok(id), id);
        if (p_.servo.live()) endServoLive();
        return;
    }
    if (cmd == "servoTiming") {
        // Nur Entwicklung: Anfahrzeiten ausprobieren, ohne neu zu flashen. Nicht gespeichert.
        const int64_t lead = r.find("leadMs").asInt(p_.servo.leadMs());
        const int64_t hold = r.find("holdMs").asInt(p_.servo.holdMs());
        const int64_t move = r.find("moveMs").asInt(p_.servo.moveMs());
        if (lead < 0 || lead > 200 || hold < 0 || hold > 500 || move < 300 || move > 3000) {
            p_.ble.send(error(id, "badArgs"), id);
            return;
        }
        p_.servo.setTiming(static_cast<uint32_t>(lead), static_cast<uint32_t>(hold), static_cast<uint32_t>(move));
        ESP_LOGI(TAG, "Servo-Zeiten: Vorlauf %lld ms, Halten %lld ms, Fahrt %lld ms", lead, hold, move);
        CborWriter w;
        w.map(5);
        w.key("id");
        w.sint(id);
        w.key("ok");
        w.boolean(true);
        w.key("leadMs");
        w.uint(static_cast<uint64_t>(lead));
        w.key("holdMs");
        w.uint(static_cast<uint64_t>(hold));
        w.key("moveMs");
        w.uint(static_cast<uint64_t>(move));
        p_.ble.send(w.data(), id);
        return;
    }
    if (cmd == "servoTest") {
        // zu → auf → zu im normalen Ablauf (Firmware-Konzept 6.3), ohne Akkusperre.
        // Die Spannungen gehen mit an die App: So sieht man am Akku, ob VSYS einbricht.
        if (p_.servo.live()) p_.servo.endLive();
        p_.ble.send(ok(id), id);
        MoveResult m[4];
        int n = 0;
        m[n++] = p_.servo.moveTo(0, params_.servoClosedUs, false);
        m[n++] = p_.servo.moveTo(params_.servoClosedUs, params_.servoOpenUs, false);
        m[n++] = p_.servo.moveTo(params_.servoOpenUs, params_.servoClosedUs, false);
        // Danach wieder dorthin, wo das Schloss vorher stand: Der gespeicherte
        // Schlossstatus bleibt so richtig (offen bleibt offen).
        if (!p_.lock.isLocked()) m[n++] = p_.servo.moveTo(params_.servoClosedUs, params_.servoOpenUs, false);
        afterServo();
        enterGame();
        int before = m[0].vsysBeforeMv, minMv = m[0].vsysMinMv;
        for (int i = 1; i < n; i++) minMv = std::min(minMv, m[i].vsysMinMv);
        if (bleConnected()) {
            CborWriter w;
            w.map(4);
            w.key("ev");
            w.text("servoTestDone");
            w.key("vsysBeforeMv");
            w.uint(static_cast<uint64_t>(before));
            w.key("vsysMinMv");
            w.uint(static_cast<uint64_t>(minMv));
            w.key("usb");
            w.boolean(p_.power.batteryLevel() == BatteryLevel::Usb);
            p_.ble.send(w.data());
        }
        return;
    }
    if (cmd == "adventureBegin") {
        const int64_t size = r.find("size").asInt(-1);
        if (size <= 0) {
            p_.ble.send(error(id, "badArgs"), id);
            return;
        }
        if (size > static_cast<int64_t>(AdventureCodec::kMaxBytes)) {
            p_.ble.send(error(id, "tooLarge"), id);
            return;
        }
        advSize_ = static_cast<uint32_t>(size);
        advCrc_ = static_cast<uint32_t>(r.find("crc32").asInt(0));
        p_.ble.beginBulk(advSize_);
        ESP_LOGI(TAG, "Abenteuer-Übertragung: %lu Byte", static_cast<unsigned long>(advSize_));
        p_.ble.send(ok(id), id);
        return;
    }
    if (cmd == "adventureCommit") {
        std::string data;
        size_t received = 0;
        if (!p_.ble.takeBulk(data, received)) {
            p_.ble.send(error(id, "notAllowed"), id); // kein adventureBegin
            return;
        }
        if (received != advSize_) {
            ESP_LOGW(TAG, "Übertragung unvollständig: %u von %lu Byte", static_cast<unsigned>(received),
                     static_cast<unsigned long>(advSize_));
            p_.ble.send(error(id, "incomplete"), id);
            return;
        }
        if (AdventureId::crc32(0, data.data(), data.size()) != advCrc_) {
            p_.ble.send(error(id, "crc"), id);
            return;
        }
        std::string detail;
        if (!installAdventure(data, detail)) {
            CborWriter w;
            w.map(4);
            w.key("id");
            w.sint(id);
            w.key("ok");
            w.boolean(false);
            w.key("err");
            w.text(detail == "storage" ? "storage" : "badArgs");
            w.key("detail");
            w.text(detail);
            p_.ble.send(w.data(), id);
            return;
        }
        CborWriter w;
        w.map(5);
        w.key("id");
        w.sint(id);
        w.key("ok");
        w.boolean(true);
        w.key("adventureId");
        w.uint(adventureId_);
        w.key("title");
        w.text(adventure_.title.view());
        w.key("waypoints");
        w.uint(adventure_.count);
        p_.ble.send(w.data(), id); // „status“ hat persist() schon gesendet
        return;
    }
    if (cmd == "adventureRead") {
        if (adventure_.empty()) {
            p_.ble.send(error(id, "noAdventure"), id);
            return;
        }
        CborWriter w;
        w.map(3);
        w.key("id");
        w.sint(id);
        w.key("ok");
        w.boolean(true);
        w.key("adventure");
        w.raw(AdventureCodec::encode(adventure_)); // als CBOR-Map, nicht als Byte-String
        p_.ble.send(w.data(), id);
        return;
    }
    if (cmd == "simulate") {
        const CborReader lat = r.find("lat"), lon = r.find("lon");
        const std::string_view mode = r.find("mode").asText("show");
        if (!lat.valid() || !lon.valid() || (mode != "show" && mode != "play") || adventure_.empty()) {
            p_.ble.send(error(id, adventure_.empty() ? "noAdventure" : "badArgs"), id);
            return;
        }
        simPos_ = {lat.asReal(), lon.asReal()};
        simPlay_ = mode == "play";
        // Optional: Zeit nur für die Simulation (Zeitfenster testen), die Uhr der Box bleibt
        const CborReader utc = r.find("utc");
        simUtc_ = utc.valid() && !utc.isNull() && utc.asInt(0) > 0 ? static_cast<UtcTime>(utc.asInt(0)) : 0;
        simActive_ = true;
        p_.ble.send(ok(id), id);
        if (screen_ != Screen::SimResult) enterGame(); // „SIMULATION“ oben anzeigen
        publishStatus();
        return;
    }
    if (cmd == "trigger") {
        if (!simActive_) {
            p_.ble.send(error(id, "notAllowed"), id);
            return;
        }
        p_.ble.send(ok(id), id); // Ergebnis kommt als Ereignis „result“
        simTrigger();
        return;
    }
    if (cmd == "simulateEnd") {
        simActive_ = false;
        simUtc_ = 0;
        p_.ble.send(ok(id), id);
        enterGame();
        publishStatus();
        return;
    }
    if (cmd == "release") {
        p_.ble.send(ok(id), id);
        vTaskDelay(pdMS_TO_TICKS(200)); // Antwort noch rausgehen lassen
        p_.ble.releaseOwner();          // trennt, danach kommt BleDisconnected
        return;
    }
    if (cmd == "reboot") {
        p_.ble.send(ok(id), id);
        vTaskDelay(pdMS_TO_TICKS(300));
        esp_restart();
    }
    p_.ble.send(error(id, "unknownCmd"), id);
}

} // namespace yarc
