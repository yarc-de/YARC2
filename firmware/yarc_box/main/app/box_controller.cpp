/**
 * @file    box_controller.cpp
 * @brief   Ablauf-Task der Box, siehe box_controller.hpp.
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "box_controller.hpp"

#include "adventure_codec.hpp"
#include "adventure_id.hpp"
#include "cbor.hpp"
#include "distance_format.hpp"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "text_catalog.hpp"

namespace yarc {

namespace {
constexpr const char *TAG = "box";
constexpr uint32_t kOffMessageMs = 600; // „Aus“ so lange zeigen, dann Display aus

/** Ergebnis als Text fürs Log. */
const char *toString(Outcome o)
{
    switch (o) {
    case Outcome::NoAdventure: return "kein Abenteuer";
    case Outcome::AlreadyFinished: return "schon geöffnet";
    case Outcome::Locked: return "gesperrt";
    case Outcome::TooLate: return "zu spät";
    case Outcome::TooEarly: return "zu früh";
    case Outcome::Distance: return "Entfernung";
    case Outcome::Reached: return "erreicht";
    case Outcome::Finished: return "geschafft";
    }
    return "?";
}
} // namespace

BoxController::BoxController(const BoxParts &parts, Params &params, Adventure &adventure)
    : p_(parts), params_(params), screens_(parts.display), engine_(adventure), adventure_(adventure)
{
    screens_.setLang(params_.boxLanguage);
    // Gespeicherten Spielstand übernehmen, wenn er zu diesem Abenteuer gehört.
    adventureId_ = AdventureId::of(adventure);
    GameState s;
    if (p_.storage.loadGameState(adventureId_, s)) {
        engine_.setState(s);
        ESP_LOGI(TAG, "Spielstand geladen: Wegpunkt %d, Versuche %u/%u%s", engine_.state().waypoint + 1,
                 engine_.state().attemptsWaypoint, engine_.state().attemptsTotal,
                 engine_.state().finished ? ", geöffnet" : "");
    } else {
        ESP_LOGI(TAG, "Kein passender Spielstand: neues Spiel");
    }
    savedState_ = engine_.state();
}

void BoxController::onTickTimer(void *self)
{
    // Läuft im esp_timer-Task: nur einreihen, nichts verarbeiten.
    // Höchstens ein Tick in der Queue: Ist der Ablauf-Task gerade beschäftigt
    // (z. B. Display-Übertragung ~100 ms), stauen sich keine Ticks vor den
    // Tasten-Events auf. Ein ausgelassener Tick schadet nicht.
    auto *bc = static_cast<BoxController *>(self);
    if (!bc->tickPending_.exchange(true)) {
        if (!bc->p_.queue.post(EventType::Tick)) bc->tickPending_ = false;
    }
}

void BoxController::run()
{
    esp_timer_create_args_t args{};
    args.callback = &BoxController::onTickTimer;
    args.arg = this;
    args.name = "tick";
    ESP_ERROR_CHECK(esp_timer_create(&args, &tickTimer_));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tickTimer_, kTickMs * 1000));

    enter(Screen::Splash);
    for (;;) {
        Event ev;
        if (p_.queue.wait(ev)) handle(ev);
    }
}

void BoxController::handle(const Event &ev)
{
    switch (ev.type) {
    case EventType::Tick:
        tickPending_ = false; // ab jetzt darf der Timer den nächsten Tick einreihen
        // Aktuelle Zeit statt ev.timeMs: Alle Zeitvergleiche im Ablauf-Task
        // nutzen dieselbe Uhr wie activity() und lastRedrawMs_.
        onTick(nowMs());
        return; // kein Bedienereignis

    case EventType::GpsUpdate:
        if (gpsTest_) sendGpsEvent();
        if (screen_ == Screen::Searching) {
            const GpsMeasurement::State st = measurement_.onFix(p_.gps.latest(), nowMs());
            if (measurement_.running()) redraw();
            else onMeasurement(st);
        }
        return; // kein Bedienereignis

    case EventType::ButtonPressStart:
        p_.buzzer.play(Sound::Click);
        lastEvent_ = "Taster gedrückt";
        break;

    case EventType::ButtonShort:
        shortPresses_++;
        lastEvent_ = "Taster kurz";
        onShortPress();
        break;

    case EventType::ButtonLongHeld:
        p_.buzzer.play(Sound::LongPress);
        lastEvent_ = "Taster lang";
        break;

    case EventType::ButtonLong:
        // In der Code-Eingabe schließt der lange Druck die Eingabe ab, sofern
        // schon etwas eingegeben wurde (Firmware-Konzept 3.4).
        if (screen_ == Screen::Rescue && (rescue_.pending() > 0 || *rescue_.digits())) {
            lastEvent_ = "Code prüfen";
            submitRescue();
            break;
        }
        // Sonst: erst jetzt, nach dem Loslassen, kann die Box wirklich ausgehen.
        shutdown(ShutdownReason::Button);
        return;

    case EventType::BootShort:
        // BOOT kurz = verriegeln (Firmware-Konzept 3.4). BOOT ist nur bei offener
        // Box erreichbar, also immer der Besitzer bzw. Spielleiter.
        p_.buzzer.play(Sound::Click);
        bootPresses_++;
        lastEvent_ = "BOOT kurz";
        if (screen_ == Screen::ResetMenu) { // im Menü: nächster Eintrag
            resetChoice_ = (resetChoice_ + 1) % 3;
            enter(Screen::ResetMenu); // Zeitgrenze neu starten
            break;
        }
        if (screen_ != Screen::LockCountdown) startLockCountdown();
        break;

    case EventType::ServiceToggle:
        lastEvent_ = "Service";
        if (screen_ == Screen::Service) enter(beforeOverlay_);
        else {
            beforeOverlay_ = screen_;
            enter(Screen::Service);
        }
        break;

    case EventType::OwnerOpen:
        // „Öffnen“ des Besitzers (Firmware-Konzept 3.4): Spielstand bleibt,
        // nichts zählt, bis wieder verriegelt wird.
        lastEvent_ = "Besitzer öffnet";
        engine_.setOwnerOpened(true);
        persist();
        openLock();
        enterGame();
        break;

    case EventType::BootHold10s:
        p_.buzzer.play(Sound::LongPress);
        lastEvent_ = "BOOT 10 s";
        if (screen_ == Screen::LockCountdown) break; // Countdown läuft: nicht dazwischen
        if (screen_ != Screen::Service && screen_ != Screen::ResetMenu) beforeOverlay_ = screen_;
        resetChoice_ = 0;
        enter(Screen::ResetMenu);
        break;

    case EventType::ResetGame:
        lastEvent_ = "Spiel neu";
        engine_.restart();
        persist();
        p_.log.clear(); // neues Spiel, neues Protokoll (Firmware-Konzept 6.6)
        enterGame();
        break;

    case EventType::DebugDump:
        dump();
        return; // kein Bedienereignis

    case EventType::BlePasskey:
        lastEvent_ = "Kopplung";
        enter(Screen::BlePin);
        break;

    case EventType::BleConnected:
        lastEvent_ = "verbunden";
        p_.led.setPattern(LedPattern::BlinkSlow);
        enter(Screen::BleConnected);
        publishStatus();
        break;

    case EventType::BleDisconnected:
        lastEvent_ = "getrennt";
        gpsTest_ = false;
        simActive_ = false; // Simulation endet mit der Verbindung (6.7)
        simUtc_ = 0;
        if (p_.servo.live()) endServoLive(); // nie mit bestromtem Servo zurücklassen
        stopBle(); // nach dem Trennen ist Bluetooth aus (Firmware-Konzept 2.1)
        break;

    case EventType::InstallTestAdventure: {
        lastEvent_ = "Test-Abenteuer";
        static Adventure test; // ca. 9,5 KB, nicht auf den Stack
        TestAdventure::build(test);
        std::string err;
        if (installAdventure(AdventureCodec::encode(test), err)) enterGame();
        else ESP_LOGE(TAG, "Test-Abenteuer: %s", err.c_str());
        break;
    }

    case EventType::BleEnable:
        lastEvent_ = "Bluetooth (Konsole)";
        if (p_.ble.state() == BleState::Off) startBle();
        break;

    case EventType::BleRequest:
        handleBleRequest();
        return; // activity() setzt handleBleRequest selbst
    }
    ESP_LOGI(TAG, "Event: %s", lastEvent_);
    p_.power.activity(); // jede Bedienung setzt das Auto-Aus zurück
}

void BoxController::onShortPress()
{
    switch (screen_) {
    case Screen::Splash:
    case Screen::Title:
        enterGame(); // Startbilder überspringen
        break;
    case Screen::Static:
        // Gesperrt mit Rettungscode im Abenteuer: der erste Druck beginnt die Eingabe
        if (engine_.phase() == Phase::Locked && !engine_.state().ownerOpened &&
            !engine_.adventure().settings.rescueCode.empty()) {
            rescue_.reset();
            rescue_.onPress(nowMs());
            enter(Screen::Rescue);
            break;
        }
        startMeasurement(); // zeigt bei Geöffnet/vom Besitzer geöffnet nur den Text erneut
        break;
    case Screen::Idle:
    case Screen::Result:
        startMeasurement();
        break;
    case Screen::Rescue:
        rescue_.onPress(nowMs());
        redraw();
        break;
    case Screen::LockCountdown:
        // Haupttaster bricht das Verriegeln ab
        sendEvent("lockCancelled");
        showInfo(TextId::LockCancelled1, TextId::LockCancelled2, false);
        break;
    case Screen::Info:
        enterGame();
        break;
    case Screen::BleConnected:
    case Screen::SimResult:
        if (simActive_) simTrigger(); // Simulation: Taster wirkt wie „Auslösen“ (6.7)
        break;                        // sonst zählen Tastendrücke nicht (Firmware-Konzept 3.3)
    case Screen::BleWaiting:
    case Screen::BlePin:
    case Screen::ServoAdjust:
        break;
    case Screen::Service:
        enter(beforeOverlay_);
        break;
    case Screen::ResetMenu:
        runResetChoice();
        break;
    case Screen::Searching: // Messung läuft schon
    case Screen::Reached:   // zeitgesteuert, gleich geht es weiter
    case Screen::NextIdle:
    case Screen::HoldToOff:
        break;
    }
}

bool BoxController::timed() const
{
    switch (screen_) {
    case Screen::Splash:
    case Screen::Title:
    case Screen::Idle:
    case Screen::Searching:
    case Screen::Reached:
    case Screen::NextIdle:
    case Screen::LockCountdown:
    case Screen::Info:
    case Screen::ResetMenu:
    case Screen::BleWaiting:
    case Screen::BlePin:
    case Screen::BleConnected:
    case Screen::ServoAdjust:
    case Screen::SimResult:
        return true;
    default:
        return false;
    }
}

void BoxController::onTick(uint32_t now)
{
    // Solange die Box von selbst weiterläuft (Startbilder, GPS-Suche bis 3 min),
    // zählt das Auto-Aus nicht. Erst wenn ein Ergebnis steht, laufen die 30 s.
    if (timed()) p_.power.activity();

    switch (p_.power.tick(now)) {
    case PowerAction::None:
        break;
    case PowerAction::WarnAutoOff:
        ESP_LOGW(TAG, "Keine Bedienung: Auto-Aus in %u s",
                 static_cast<unsigned>(PowerManager::kWarnBeforeMs / 1000));
        p_.buzzer.play(Sound::Warning);
        break;
    case PowerAction::Shutdown:
        shutdown(p_.power.shutdownReason());
        return;
    }

    // Haupttaster wird gehalten: Fortschritt bis „Loslassen = Aus“ zeigen.
    // Ab 0,5 s, damit ein normaler kurzer Druck den Bildschirm nicht wechselt.
    // In der Code-Eingabe nach der ersten Ziffer nicht: dort heißt „lang“ „prüfen“.
    const bool rescueBusy = screen_ == Screen::Rescue && (rescue_.pending() > 0 || *rescue_.digits());
    if (!rescueBusy && p_.mainButton.isPressed() && p_.mainButton.heldMs() >= 500) {
        if (screen_ != Screen::HoldToOff) {
            beforeOverlay_ = screen_;
            enter(Screen::HoldToOff);
        } else {
            redraw();
        }
        return;
    }
    if (screen_ == Screen::HoldToOff) enter(beforeOverlay_); // vor 2 s losgelassen

    // LED-Test vorbei: wieder das Muster des Bildschirms
    if (ledTestUntilMs_ && static_cast<int32_t>(now - ledTestUntilMs_) >= 0) {
        ledTestUntilMs_ = 0;
        p_.led.setPattern(bleConnected() ? LedPattern::BlinkSlow : LedPattern::Off);
    }

    // Taster vom Einschalten ≥ 3 s gehalten: Bluetooth an (Firmware-Konzept 2.1)
    if (!bleStarted_ && p_.mainButton.heldSinceBoot() && p_.mainButton.heldMs() >= kBleHoldMs) {
        startBle();
        return;
    }

    const uint32_t shown = now - screenSinceMs_;
    switch (screen_) {
    case Screen::BleWaiting:
        if (now - bleSinceMs_ >= kBleWaitMs) stopBle();          // 60 s ohne Verbindung
        else if (now - lastRedrawMs_ >= kRefreshMs) redraw();    // Restzeit
        break;
    case Screen::BlePin:
        if (p_.ble.state() == BleState::Advertising) enter(Screen::BleWaiting); // Kopplung gescheitert
        break;
    case Screen::Splash:
        if (shown < kSplashMs) break;
        // Titel nur beim ersten Einschalten mit diesem Abenteuer
        if (!engine_.adventure().empty() && !engine_.state().started) {
            engine_.markStarted();
            persist();
            enter(Screen::Title);
        } else {
            enterGame();
        }
        break;
    case Screen::Title:
        if (shown >= kTitleMs) enterGame();
        break;
    case Screen::Idle:
        if (shown >= kIdleMs) startMeasurement();
        break;
    case Screen::Searching:
        if (!measurement_.running()) break;
        measurement_.onTick(now); // Zeitgrenze prüfen
        if (!measurement_.running()) onMeasurement(measurement_.state());
        else if (now - lastRedrawMs_ >= kRefreshMs) redraw(); // Restzeit herunterzählen
        break;
    case Screen::Reached:
        if (shown < kReachedMs) break;
        if (last_.continueNext) {
            // autoNext: Startnachricht des neuen Wegpunkts, dann mit derselben
            // Position weiter auswerten (zählt nicht als Versuch).
            shown_ = GameTexts::idle(engine_);
            enter(Screen::NextIdle);
        } else {
            shutdown(ShutdownReason::StepDone); // Firmware-Konzept 3.2: autoNext aus → Aus
        }
        break;
    case Screen::NextIdle:
        if (shown >= kIdleMs) {
            const UtcTime t = lastTime_ + static_cast<UtcTime>((kReachedMs + kIdleMs) / 1000);
            const EvalResult r = engine_.evaluate(lastPos_, t, EvalMode::Free);
            logResult(r);
            showOutcome(r);
        }
        break;
    case Screen::Service:
        if (now - lastRedrawMs_ >= kRefreshMs) redraw();
        break;
    case Screen::LockCountdown:
        if (now - countdownStepMs_ < 1000) break;
        countdownStepMs_ += 1000;
        if (--countdownLeft_ <= 0) {
            finishLock();
        } else {
            p_.buzzer.play(Sound::Tick);
            redraw();
            if (bleConnected()) {
                CborWriter w;
                w.map(2);
                w.key("ev");
                w.text("countdown");
                w.key("left");
                w.uint(static_cast<uint64_t>(countdownLeft_));
                p_.ble.send(w.data());
            }
        }
        break;
    case Screen::ResetMenu:
        if (shown >= kMenuTimeoutMs) enter(beforeOverlay_); // nichts gewählt: zurück
        break;
    case Screen::ServoAdjust:
        if (now - servoLiveMs_ >= kServoLiveTimeoutMs) endServoLive(); // App vergessen: Servo aus
        break;
    case Screen::Info:
        if (shown < kInfoMs) break;
        if (infoThenOff_) shutdown(ShutdownReason::StepDone);
        else enterGame();
        break;
    case Screen::Rescue:
        if (rescue_.onTick(now)) redraw(); // Ziffer nach 1,5 s Pause fertig
        break;
    default:
        break;
    }
}

void BoxController::enterGame()
{
    if (bleConnected()) { // App steuert: kein Spielbildschirm, keine Messung
        p_.led.setPattern(LedPattern::BlinkSlow);
        enter(Screen::BleConnected);
        return;
    }
    if (engine_.state().ownerOpened && engine_.phase() != Phase::Empty) {
        // Vom Besitzer geöffnet: nichts messen, bis wieder verriegelt wird
        shown_ = DisplayLines{};
        shown_.add(TextCatalog::get(TextId::OwnerOpened1, params_.boxLanguage));
        shown_.add(TextCatalog::get(TextId::OwnerOpened2, params_.boxLanguage));
        p_.led.setPattern(LedPattern::Off);
        enter(Screen::Static);
        return;
    }
    switch (engine_.phase()) {
    case Phase::Empty:
        shown_ = DisplayLines{};
        shown_.add(TextCatalog::get(TextId::NoAdventure1, params_.boxLanguage));
        shown_.add(TextCatalog::get(TextId::NoAdventure2, params_.boxLanguage));
        p_.led.setPattern(LedPattern::Off);
        enter(Screen::Static);
        break;
    case Phase::Locked: {
        EvalResult r;
        r.outcome = Outcome::Locked;
        shown_ = GameTexts::result(engine_, r, 0);
        p_.led.setPattern(LedPattern::DoubleFlash);
        enter(Screen::Static); // Rettungscode an der Box folgt in 4c
        break;
    }
    case Phase::Finished:
        shown_ = GameTexts::idle(engine_);
        p_.led.setPattern(LedPattern::On);
        enter(Screen::Static);
        // Geschafft, aber das Schloss ist noch zu (z. B. Strom weg beim Öffnen):
        // jetzt öffnen (Architektur 3.2).
        if (p_.lock.isLocked()) openLock();
        break;
    case Phase::Ready:
        shown_ = GameTexts::idle(engine_);
        p_.led.setPattern(LedPattern::Off);
        enter(Screen::Idle);
        break;
    }
}

void BoxController::startMeasurement()
{
    if (engine_.phase() != Phase::Ready || engine_.state().ownerOpened) {
        enterGame(); // gesperrt, geöffnet oder vom Besitzer geöffnet: nichts zu messen
        return;
    }
    if (p_.gps.simulated()) {
        if (p_.simScript.enabled()) {
            // Nächster Skriptschritt: Position (und ggf. Uhrzeit) setzen. Nach einem
            // Neustart mit gespeichertem Spielstand passende Stelle im Skript suchen.
            p_.simScript.syncTo(engine_.state().waypoint);
            const int step = p_.simScript.index() + 1;
            const SimStep s = p_.simScript.next();
            const Adventure &a = engine_.adventure();
            p_.gps.simSetPosition(TestAdventure::north(a.waypoints[s.waypoint].target, s.northM));
            if (s.localMinute >= 0) p_.gps.simSetTime(TestAdventure::atLocalMinute(p_.gps.simTime(), s.localMinute));
            ESP_LOGI(TAG, "Sim-Skript %d/%d: %.0f m nördlich von Wegpunkt %d", step, SimScript::count(),
                     static_cast<double>(s.northM), s.waypoint + 1);
        }
        p_.gps.simRestartAcquisition(); // jede Messung sucht neu, wie das Modul nach dem Einschalten
    }
    GpsQuality q;
    q.minSatellites = params_.minSatellites;
    q.maxHdop = params_.maxHdop;
    measurement_.start(nowMs(), p_.gps.simulated() ? kSimTimeoutMs : GpsMeasurement::kTimeoutMs, q);
    p_.led.setPattern(LedPattern::Breathe);
    enter(Screen::Searching);
}

void BoxController::onMeasurement(GpsMeasurement::State st)
{
    if (st == GpsMeasurement::State::Done) {
        lastPos_ = measurement_.position();
        lastTime_ = measurement_.time();
        ESP_LOGI(TAG, "Messung: %.6f %.6f aus %d Positionen", lastPos_.lat, lastPos_.lon, measurement_.samples());
        const EvalResult r = engine_.evaluate(lastPos_, lastTime_, EvalMode::Play);
        logResult(r);
        showOutcome(r);
        return;
    }
    if (st != GpsMeasurement::State::NoFix && st != GpsMeasurement::State::BadFix) return;

    // Gescheiterte Messung: zählt nicht, steht aber im Protokoll.
    const bool noFix = st == GpsMeasurement::State::NoFix;
    const GpsFix f = p_.gps.latest();
    const int vsys = p_.power.batteryLevel() == BatteryLevel::Usb ? 0 : p_.power.vsysMv(); // 0 = USB
    p_.log.append(LogEntry::gpsFailure(noFix, engine_.state().waypoint, f.hasTime ? f.time : 0,
                                       measurement_.lastSatellites(), measurement_.lastHdop(), vsys,
                                       p_.gps.simulated()));
    if (noFix) {
        ESP_LOGW(TAG, "Messung: kein GPS-Fix");
        showGpsError(TextId::NoGps, TextId::NoAttempt);
    } else {
        ESP_LOGW(TAG, "Messung: GPS zu ungenau (%u Sat, HDOP %.1f)", measurement_.lastSatellites(),
                 static_cast<double>(measurement_.lastHdop()));
        showGpsError(TextId::GpsBad, TextId::GoOutside);
    }
}

void BoxController::showGpsError(TextId first, TextId second)
{
    const Lang lang = engine_.adventure().settings.language; // Spieltexte: Sprache des Abenteuers
    shown_ = DisplayLines{};
    shown_.add(TextCatalog::get(first, lang));
    shown_.add(TextCatalog::get(second, lang));
    if (second != TextId::NoAttempt) shown_.add(TextCatalog::get(TextId::NoAttempt, lang));
    p_.buzzer.play(Sound::Error);
    p_.led.setPattern(LedPattern::DoubleFlash);
    p_.power.activity(); // ab jetzt laufen die 30 s
    enter(Screen::Result);
}

void BoxController::showOutcome(const EvalResult &r)
{
    last_ = r;
    ESP_LOGI(TAG, "Auswertung WP %d: %s, %.0f m, %s, Versuche übrig %d", r.waypoint + 1, toString(r.outcome),
             r.distanceM, r.counted ? "gezählt" : "zählt nicht", r.attemptsLeft);
    shown_ = GameTexts::result(engine_, r, lastTime_);
    if (r.stateChanged) persist(); // erst speichern, dann anzeigen (Stromausfall)
    p_.power.activity(); // Ergebnis steht: ab jetzt laufen die 30 s bis Auto-Aus

    switch (r.outcome) {
    case Outcome::Distance:
        p_.buzzer.play(r.lockedNow ? Sound::Error : DistanceFormat::isNear(r.distanceM) ? Sound::Near : Sound::Far);
        p_.led.setPattern(r.lockedNow ? LedPattern::DoubleFlash : LedPattern::On);
        enter(Screen::Result);
        break;
    case Outcome::Reached:
        p_.buzzer.play(Sound::Reached);
        p_.led.setPattern(LedPattern::On);
        enter(Screen::Reached);
        break;
    case Outcome::Finished:
        p_.buzzer.play(Sound::Fanfare);
        p_.led.setPattern(LedPattern::On);
        enter(Screen::Result); // erst die Schlussnachricht, dann das Schloss
        if (r.openBox) openLock(); // blockiert ca. 1 s, danach Display neu (Rev 1)
        break;
    case Outcome::TooEarly:
    case Outcome::TooLate:
    case Outcome::Locked:
        p_.buzzer.play(Sound::Error);
        p_.led.setPattern(LedPattern::DoubleFlash);
        enter(Screen::Result);
        break;
    case Outcome::AlreadyFinished:
    case Outcome::NoAdventure:
        enterGame();
        break;
    }
}

void BoxController::afterServo()
{
    // Rev 1: Der 5-V-Wandler stört den I²C-Bus, das Display kann danach falsch
    // eingestellt oder leer sein. Neusenden des Bildes reicht nicht immer
    // (Test 30.11.2026), deshalb komplett neu starten und neu zeichnen.
    if (!p_.display.restart()) ESP_LOGW(TAG, "Display nach Servofahrt nicht erreichbar");
    p_.display.setBrightness(params_.brightness);
    p_.display.setRotated(params_.rotated);
    redraw();
}

void BoxController::openLock()
{
    p_.lock.open();
    afterServo();
}

LockResult BoxController::closeLock()
{
    const LockResult r = p_.lock.close();
    afterServo();
    return r;
}

void BoxController::applyParams()
{
    p_.display.setBrightness(params_.brightness);
    p_.display.setRotated(params_.rotated);
    p_.buzzer.setVolume(params_.volume);
    p_.led.setEnabled(params_.ledEnabled);
    p_.power.setAutoOff(params_.autoOffS);
    screens_.setLang(params_.boxLanguage);
    p_.ble.setName(params_.bleName);
    if (p_.gps.simulated() != params_.gpsSimulated) p_.gps.setSimulated(params_.gpsSimulated);
}

void BoxController::startLockCountdown()
{
    if (!p_.power.canLock()) {
        showInfo(TextId::ChargeFirst, TextId::Count, false); // Akku < 3,5 V (4.2)
        return;
    }
    countdownLeft_ = kLockCountdownS;
    countdownStepMs_ = nowMs();
    p_.buzzer.play(Sound::Tick);
    p_.led.setPattern(LedPattern::BlinkSecond);
    enter(Screen::LockCountdown);
}

void BoxController::finishLock()
{
    p_.buzzer.play(Sound::LockDone);
    p_.led.setPattern(LedPattern::Off);
    const LockResult res = closeLock(); // blockiert ca. 1 s
    switch (res) {
    case LockResult::Ok: {
        // BOOT (Auto): nach dem Ende neu scharf machen, sonst fortsetzen.
        // App: Modus wie gewählt (Firmware-Konzept 3.4).
        const bool restart = lockMode_ == LockMode::Restart ||
                             (lockMode_ == LockMode::Auto && engine_.phase() == Phase::Finished);
        if (restart) {
            engine_.restart(); // Wegpunkt 1, Versuche 0
            p_.log.clear();
        } else {
            engine_.setOwnerOpened(false); // „Verriegeln und fortsetzen“
        }
        lockMode_ = LockMode::Auto;
        persist();
        ESP_LOGI(TAG, "Verriegelt, Spiel bei Wegpunkt %d", engine_.state().waypoint + 1);
        if (bleConnected()) {
            sendEvent("locked");
            publishStatus();
            enterGame(); // zurück zu „Verbunden“
        } else {
            // Danach aus: Sonst würde gleich am Versteck gemessen und ein Versuch zählen.
            showInfo(TextId::LockIn1, TextId::Count, true);
        }
        break;
    }
    case LockResult::LowBattery:
        lockMode_ = LockMode::Auto;
        sendEvent("lockFailed");
        showInfo(TextId::ChargeFirst, TextId::Count, false);
        break;
    case LockResult::Aborted:
        lockMode_ = LockMode::Auto;
        sendEvent("lockFailed");
        p_.buzzer.play(Sound::Error);
        showInfo(TextId::BatteryLow, TextId::ChargeFirst, false);
        break;
    }
}

void BoxController::showInfo(TextId a, TextId b, bool thenOff)
{
    shown_ = DisplayLines{};
    shown_.add(TextCatalog::get(a, params_.boxLanguage));
    if (b != TextId::Count) shown_.add(TextCatalog::get(b, params_.boxLanguage));
    infoThenOff_ = thenOff;
    if (!thenOff) p_.led.setPattern(LedPattern::Off);
    enter(Screen::Info);
}

void BoxController::runResetChoice()
{
    switch (resetChoice_) {
    case 0:
        // Besitzer löschen: alle Kopplungen weg, Spielstand bleibt (Firmware-Konzept 2.3).
        // Ein neues Handy kann danach mit PIN koppeln.
        ESP_LOGW(TAG, "Reset-Menü: Besitzer löschen");
        p_.ble.releaseOwner();
        p_.buzzer.play(Sound::LockDone);
        showInfo(TextId::ResetDone, TextId::Count, false);
        break;
    case 1:
        // Alles löschen: Kopplungen, Parameter, Spielstand, Schlossstatus, Protokoll.
        // Danach Neustart mit Standardwerten.
        ESP_LOGW(TAG, "Reset-Menü: Werksreset");
        p_.buzzer.play(Sound::LockDone);
        showInfo(TextId::ResetDone, TextId::Count, false);
        p_.ble.releaseOwner();
        p_.log.clear();
        p_.advStore.remove();
        p_.storage.eraseAll();
        p_.buzzer.waitIdle(1500);
        vTaskDelay(pdMS_TO_TICKS(1000)); // „Gelöscht“ lesbar lassen
        esp_restart();
        break;
    default:
        enter(beforeOverlay_);
        break;
    }
}

void BoxController::submitRescue()
{
    const auto code = rescue_.onLongPress(); // offene Ziffer wird mit übernommen
    if (engine_.applyRescueCode(code.view())) {
        ESP_LOGI(TAG, "Rettungscode richtig: Versuche zurückgesetzt");
        persist();
        p_.buzzer.play(Sound::Reached);
        enterGame(); // Bereit: Startnachricht, dann Messung
    } else {
        ESP_LOGW(TAG, "Rettungscode falsch: '%s'", code.c_str());
        p_.buzzer.play(Sound::Error);
        showInfo(TextId::WrongCode, TextId::Count, false);
    }
}

void BoxController::persist()
{
    if (engine_.state() == savedState_) return; // nichts geändert: Flash schonen
    if (p_.storage.saveGameState(adventureId_, engine_.state())) savedState_ = engine_.state();
    publishStatus(); // App über die Änderung informieren (nur bei Verbindung)
}

void BoxController::logResult(const EvalResult &r, bool simulated)
{
    if (r.outcome == Outcome::NoAdventure || r.outcome == Outcome::AlreadyFinished) return;
    const int vsys = p_.power.batteryLevel() == BatteryLevel::Usb ? 0 : p_.power.vsysMv(); // 0 = USB
    p_.log.append(LogEntry::fromResult(r, lastPos_, lastTime_, simulated ? 0 : measurement_.lastSatellites(),
                                       simulated ? 0.0f : measurement_.lastHdop(), vsys,
                                       simulated || p_.gps.simulated()));
}

void BoxController::dump()
{
    const GameState &s = engine_.state();
    ESP_LOGI(TAG, "Spielstand: Wegpunkt %d/%d, Versuche Wegpunkt %u, gesamt %u, übrig %d, %s%s%s",
             s.waypoint + 1, engine_.adventure().waypointCount(), s.attemptsWaypoint, s.attemptsTotal,
             engine_.attemptsLeft(), s.finished ? "geöffnet" : "läuft", s.ownerOpened ? ", vom Besitzer geöffnet" : "",
             s.hasLast ? ", letzte Position gemerkt" : "");
    const int n = p_.log.count();
    ESP_LOGI(TAG, "Protokoll: %d Einträge (neueste zuletzt)", n);
    for (int i = n > 20 ? n - 20 : 0; i < n; i++) { // höchstens die letzten 20
        LogEntry e;
        if (!p_.log.read(i, e)) continue;
        const CivilTime t = toCivil(e.utc, TestAdventure::kOffsetMin);
        ESP_LOGI(TAG, "  %3d %02d.%02d. %02d:%02d WP%u %-13s %5lu m  %2u Sat  HDOP %u.%u  %s%s", i + 1, t.day,
                 t.month, t.hour, t.minute, e.waypoint + 1, toString(e.result),
                 static_cast<unsigned long>(e.distanceM), e.satellites, e.hdop10 / 10, e.hdop10 % 10,
                 e.vsysMv ? "Akku" : "USB", e.flags & kLogSimulated ? " SIM" : "");
    }
}

void BoxController::enter(Screen screen)
{
    screen_ = screen;
    screenSinceMs_ = nowMs();
    redraw();
}

void BoxController::redraw()
{
    if (p_.servo.live()) return; // Rev 1: kein I²C, solange der Boost läuft
    lastRedrawMs_ = nowMs();
    const char *version = esp_app_get_description()->version;
    switch (screen_) {
    case Screen::Splash:
        screens_.splash(version);
        break;
    case Screen::Title:
        screens_.title(engine_.adventure().title.c_str());
        break;
    case Screen::Idle:
    case Screen::Result:
    case Screen::Reached:
    case Screen::NextIdle:
    case Screen::Static:
        screens_.lines(shown_);
        break;
    case Screen::Searching:
        screens_.searching(engine_.adventure().settings.language, measurement_.lastSatellites(),
                           measurement_.lastHdop(), measurement_.samples(), measurement_.secondsLeft(nowMs()),
                           p_.gps.simulated());
        break;
    case Screen::Service: {
        const ServiceInfo info{
            version,
            p_.power.vsysMv(),
            p_.power.batteryLevel(),
            p_.powerHw.resetReason(),
            p_.power.secondsUntilAutoOff(),
            shortPresses_,
            bootPresses_,
            lastEvent_,
            nowMs() / 1000,
        };
        screens_.service(info);
        break;
    }
    case Screen::HoldToOff:
        screens_.holdToPowerOff(p_.mainButton.heldMs());
        break;
    case Screen::ResetMenu:
        screens_.resetMenu(resetChoice_);
        break;
    case Screen::LockCountdown: {
        DisplayLines l;
        l.add(TextCatalog::get(TextId::LockIn1, params_.boxLanguage));
        l.add(TextCatalog::get(TextId::LockIn2, params_.boxLanguage, {std::to_string(countdownLeft_)}));
        screens_.lines(l);
        break;
    }
    case Screen::Info:
        screens_.lines(shown_);
        break;
    case Screen::Rescue:
        screens_.rescue(rescue_.digits(), rescue_.pending());
        break;
    case Screen::BleWaiting: {
        const uint32_t used = nowMs() - bleSinceMs_;
        screens_.bleWaiting(p_.ble.name(), p_.ble.hasOwner(),
                            used >= kBleWaitMs ? 0 : static_cast<int>((kBleWaitMs - used + 999) / 1000));
        break;
    }
    case Screen::BlePin:
        screens_.blePin(p_.ble.passkey());
        break;
    case Screen::BleConnected:
        screens_.bleConnected(p_.ble.name(), simActive_);
        break;
    case Screen::SimResult:
        screens_.simResult(shown_);
        break;
    case Screen::ServoAdjust:
        break; // gezeichnet vor dem Einschalten der 5 V (ble_commands.cpp)
    }
}

void BoxController::shutdown(ShutdownReason reason)
{
    // Ablauf wie in der Test-App: Ton, „Aus“, Display aus, dann Versorgung weg.
    p_.led.setPattern(LedPattern::Off);
    if (reason != ShutdownReason::StepDone) p_.buzzer.stop(); // Erreicht-Melodie ausklingen lassen
    p_.buzzer.play(Sound::PowerOff);
    screens_.poweringOff(reason);
    vTaskDelay(pdMS_TO_TICKS(kOffMessageMs));
    p_.display.clear();
    p_.display.flush();
    p_.display.setOn(false);
    p_.buzzer.waitIdle(1500);

    p_.power.shutdown(reason); // kehrt nur zurück, wenn USB über JP3 hält

    // Box läuft weiter (USB): wieder einschalten und das Spiel zeigen.
    p_.display.setOn(true);
    lastEvent_ = "Aus verhindert (USB)";
    enterGame();
    // Nach dem Verriegeln bzw. Erreichen nicht von selbst messen: Die Box liegt
    // vielleicht schon im Versteck. Erst ein Tastendruck startet die Messung.
    if (reason == ShutdownReason::StepDone && screen_ == Screen::Idle) screen_ = Screen::Result;
}

} // namespace yarc
