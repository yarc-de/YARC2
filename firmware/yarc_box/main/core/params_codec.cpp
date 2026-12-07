/**
 * @file    params_codec.cpp
 * @brief   Parameter ↔ CBOR, siehe params_codec.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "params_codec.hpp"

#include <cmath>
#include <cstring>

namespace yarc {

namespace {
const char *const kLangs[] = {"de", "en", "fr", "it", "es"};
const char *const kVolumes[] = {"off", "quiet", "loud"};

/** Ganzzahl im Bereich lo–hi. */
bool intIn(const CborReader &v, int64_t lo, int64_t hi, int64_t &out)
{
    if (v.type() != CborType::Uint && v.type() != CborType::Nint) return false;
    out = v.asInt();
    return out >= lo && out <= hi;
}

/** Bluetooth-Name: 1–12 Zeichen, nur Buchstaben, Ziffern, '-', '_', Leerzeichen (ASCII). */
bool validName(std::string_view s)
{
    if (s.size() > 12) return false;
    for (char c : s) {
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
                        c == '_' || c == ' ';
        if (!ok) return false;
    }
    return true;
}
} // namespace

const char *langCode(Lang l)
{
    const auto i = static_cast<unsigned>(l);
    return i < 5 ? kLangs[i] : "de";
}

void ParamsCodec::write(CborWriter &w, const Params &p)
{
    w.key("servoClosedUs");
    w.uint(p.servoClosedUs);
    w.key("servoOpenUs");
    w.uint(p.servoOpenUs);
    w.key("minSatellites");
    w.uint(p.minSatellites);
    w.key("maxHdop");
    w.real(std::round(p.maxHdop * 10) / 10.0); // eine Nachkommastelle, ohne Float-Reste
    w.key("autoOffS");
    w.uint(p.autoOffS);
    w.key("volume");
    w.text(kVolumes[static_cast<unsigned>(p.volume) % 3]);
    w.key("led");
    w.boolean(p.ledEnabled);
    w.key("brightness");
    w.uint(p.brightness);
    w.key("rotated");
    w.boolean(p.rotated);
    w.key("language");
    w.text(langCode(p.boxLanguage));
    w.key("bleName");
    w.text(p.bleName);
    w.key("yards");
    w.boolean(p.yards);
    w.key("gpsSim");
    w.boolean(p.gpsSimulated);
}

bool ParamsCodec::apply(const CborReader &map, Params &out, std::string &error)
{
    if (map.type() != CborType::Map) {
        error = "map";
        return false;
    }
    Params p = out; // auf einer Kopie prüfen und ändern, erst am Ende übernehmen
    for (size_t i = 0; i < map.size(); i++) {
        CborReader k, v;
        if (!map.entry(i, k, v) || k.type() != CborType::Text) {
            error = "map";
            return false;
        }
        const std::string_view key = k.asText();
        error = std::string(key);
        int64_t n = 0;
        if (key == "servoClosedUs" || key == "servoOpenUs") {
            if (!intIn(v, 500, 2500, n)) return false;
            (key == "servoClosedUs" ? p.servoClosedUs : p.servoOpenUs) = static_cast<uint16_t>(n);
        } else if (key == "minSatellites") {
            if (!intIn(v, 3, 12, n)) return false;
            p.minSatellites = static_cast<uint8_t>(n);
        } else if (key == "maxHdop") {
            const double h = v.asReal(-1);
            if (!(h >= 1.0 && h <= 10.0)) return false;
            p.maxHdop = static_cast<float>(h);
        } else if (key == "autoOffS") {
            if (!intIn(v, 10, 600, n)) return false;
            p.autoOffS = static_cast<uint16_t>(n);
        } else if (key == "volume") {
            const std::string_view s = v.asText();
            int found = -1;
            for (int j = 0; j < 3; j++) if (s == kVolumes[j]) found = j;
            if (found < 0) return false;
            p.volume = static_cast<Volume>(found);
        } else if (key == "led" || key == "rotated" || key == "yards" || key == "gpsSim") {
            if (v.type() != CborType::True && v.type() != CborType::False) return false;
            (key == "led"       ? p.ledEnabled
             : key == "rotated" ? p.rotated
             : key == "yards"   ? p.yards
                                : p.gpsSimulated) = v.asBool();
        } else if (key == "brightness") {
            if (!intIn(v, 0, 255, n)) return false;
            p.brightness = static_cast<uint8_t>(n);
        } else if (key == "language") {
            const std::string_view s = v.asText();
            int found = -1;
            for (int j = 0; j < 5; j++) if (s == kLangs[j]) found = j;
            if (found < 0) return false;
            p.boxLanguage = static_cast<Lang>(found);
        } else if (key == "bleName") {
            const std::string_view s = v.asText("\x01"); // kein Text → ungültig
            if (v.type() != CborType::Text || !validName(s)) return false;
            std::memset(p.bleName, 0, sizeof p.bleName);
            std::memcpy(p.bleName, s.data(), s.size());
        } else {
            return false; // unbekannter Schlüssel: lieber ablehnen als still ignorieren
        }
    }
    // Endlagen müssen sich unterscheiden, sonst fährt der Servo nie
    if (p.servoClosedUs == p.servoOpenUs) {
        error = "servoOpenUs";
        return false;
    }
    error.clear();
    out = p;
    return true;
}

} // namespace yarc
