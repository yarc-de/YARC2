/**
 * @file    adventure_codec.cpp
 * @brief   Abenteuer ↔ CBOR, siehe adventure_codec.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "adventure_codec.hpp"

#include <cstdio>

#include "cbor.hpp"
#include "charset.hpp"

namespace yarc {

namespace {

const char *const kLangs[] = {"de", "en", "fr", "it", "es"};

/** Zwei bzw. vier Ziffern ab p lesen, false bei Nicht-Ziffer. */
bool digits(std::string_view s, size_t pos, int n, int &out)
{
    if (pos + n > s.size()) return false;
    out = 0;
    for (int i = 0; i < n; i++) {
        const char c = s[pos + i];
        if (c < '0' || c > '9') return false;
        out = out * 10 + (c - '0');
    }
    return true;
}

/** Text in einen FixedString, mit Prüfung von Länge und Zeichenvorrat. */
template <size_t N>
bool takeText(const CborReader &v, FixedString<N> &dst, bool allowNewline, bool required)
{
    if (v.isNull() || !v.valid()) {
        dst.assign("");
        return !required;
    }
    if (v.type() != CborType::Text) return false;
    const std::string_view s = v.asText();
    if (s.size() > FixedString<N>::capacity()) return false;
    if (!boxCanShowText(s, allowNewline)) return false;
    dst.assign(s);
    return true;
}

/** Zahl (Ganz- oder Kommazahl). */
bool isNumber(const CborReader &v)
{
    return v.type() == CborType::Uint || v.type() == CborType::Nint || v.type() == CborType::Real;
}

} // namespace

bool AdventureCodec::parseIsoTime(std::string_view s, UtcTime &utc, int16_t &offsetMin)
{
    CivilTime c{};
    // JJJJ-MM-TTTHH:MM
    if (!digits(s, 0, 4, c.year) || s.size() < 16 || s[4] != '-' || !digits(s, 5, 2, c.month) || s[7] != '-' ||
        !digits(s, 8, 2, c.day) || (s[10] != 'T' && s[10] != ' ') || !digits(s, 11, 2, c.hour) || s[13] != ':' ||
        !digits(s, 14, 2, c.minute))
        return false;
    size_t p = 16;
    if (p < s.size() && s[p] == ':') { // Sekunden
        if (!digits(s, p + 1, 2, c.second)) return false;
        p += 3;
        if (p < s.size() && (s[p] == '.' || s[p] == ',')) { // Bruchteile übergehen
            p++;
            while (p < s.size() && s[p] >= '0' && s[p] <= '9') p++;
        }
    }
    int off = 0;
    if (p < s.size()) {
        if (s[p] == 'Z' && p + 1 == s.size()) {
            off = 0;
        } else if ((s[p] == '+' || s[p] == '-') && p + 6 == s.size() && s[p + 3] == ':') {
            int h = 0, m = 0;
            if (!digits(s, p + 1, 2, h) || !digits(s, p + 4, 2, m) || h > 14 || m > 59) return false;
            off = (h * 60 + m) * (s[p] == '-' ? -1 : 1);
        } else {
            return false;
        }
    }
    if (c.month < 1 || c.month > 12 || c.day < 1 || c.day > 31 || c.hour > 23 || c.minute > 59 || c.second > 60)
        return false;
    utc = toUtc(c, off);
    offsetMin = static_cast<int16_t>(off);
    return true;
}

std::string AdventureCodec::formatIsoTime(UtcTime utc, int16_t offsetMin)
{
    const CivilTime c = toCivil(utc, offsetMin);
    const int a = offsetMin < 0 ? -offsetMin : offsetMin;
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:%02d%c%02d:%02d", c.year, c.month, c.day, c.hour,
                  c.minute, c.second, offsetMin < 0 ? '-' : '+', a / 60, a % 60);
    return buf;
}

bool AdventureCodec::decode(std::string_view data, Adventure &out, std::string &error)
{
    if (data.size() > kMaxBytes) {
        error = "tooLarge";
        return false;
    }
    const CborReader root(data.data(), data.size());
    if (root.type() != CborType::Map || root.encodedSize() != data.size()) {
        error = "cbor";
        return false;
    }
    out.clear(); // nicht „out = Adventure{}“: 9,5 KB auf dem Stack (siehe Adventure::clear)

    const CborReader schema = root.find("schema");
    if (schema.valid() && (schema.asInt(-1) < 1 || schema.asInt(-1) > kSchema)) {
        error = "schema";
        return false;
    }
    if (!takeText(root.find("title"), out.title, false, false)) {
        error = "title";
        return false;
    }

    // ── Einstellungen ──
    const CborReader st = root.find("settings");
    if (st.valid() && !st.isNull()) {
        if (st.type() != CborType::Map) {
            error = "settings";
            return false;
        }
        Settings &s = out.settings;
        const CborReader lang = st.find("language");
        if (lang.valid()) {
            int found = -1;
            for (int i = 0; i < 5; i++) if (lang.asText() == kLangs[i]) found = i;
            if (found < 0) {
                error = "settings.language";
                return false;
            }
            s.language = static_cast<Lang>(found);
        }
        const CborReader units = st.find("units");
        if (units.valid()) {
            if (units.asText() == "metric") s.units = Units::Metric;
            else if (units.asText() == "imperial") s.units = Units::Imperial;
            else {
                error = "settings.units";
                return false;
            }
        }
        const CborReader mat = st.find("maxAttemptsTotal");
        if (mat.valid() && !mat.isNull()) {
            const int64_t n = mat.asInt(-1);
            if (n < 0 || n > 9999) {
                error = "settings.maxAttemptsTotal";
                return false;
            }
            s.maxAttemptsTotal = static_cast<uint16_t>(n);
        }
        if (!takeText(st.find("rescueCode"), s.rescueCode, false, false)) {
            error = "settings.rescueCode";
            return false;
        }
        const CborReader tf = st.find("timeFmt");
        if (tf.valid() && !tf.isNull()) {
            if (tf.asText() == "h24") s.timeFmt = TimeFmt::H24;
            else if (tf.asText() == "h12") s.timeFmt = TimeFmt::H12;
            else {
                error = "settings.timeFmt";
                return false;
            }
            s.hasTimeFmt = true;
        }
        const CborReader df = st.find("dateFmt");
        if (df.valid() && !df.isNull()) {
            if (df.asText() == "dmy") s.dateFmt = DateFmt::Dmy;
            else if (df.asText() == "mdy") s.dateFmt = DateFmt::Mdy;
            else if (df.asText() == "ymd") s.dateFmt = DateFmt::Ymd;
            else {
                error = "settings.dateFmt";
                return false;
            }
            s.hasDateFmt = true;
        }
        s.autoNext = st.find("autoNext").asBool(false);
    }

    // ── Wegpunkte ──
    const CborReader wps = root.find("waypoints");
    if (wps.type() != CborType::Array || wps.size() < 1 || wps.size() > static_cast<size_t>(kMaxWaypoints)) {
        error = "waypoints";
        return false;
    }
    for (size_t i = 0; i < wps.size(); i++) {
        const CborReader w = wps.at(i);
        Waypoint &wp = out.waypoints[i];
        char prefix[32];
        std::snprintf(prefix, sizeof prefix, "waypoints[%u].", static_cast<unsigned>(i));
        auto fail = [&](const char *field) {
            error = std::string(prefix) + field;
            return false;
        };
        if (w.type() != CborType::Map) return fail("");
        // Titel nur für Protokoll und Service: zu lang wird gekürzt statt abgelehnt
        const CborReader title = w.find("title");
        if (title.type() == CborType::Text) wp.title.assign(title.asText());
        const CborReader lat = w.find("lat"), lon = w.find("lon");
        if (!isNumber(lat) || lat.asReal() < -90 || lat.asReal() > 90) return fail("lat");
        if (!isNumber(lon) || lon.asReal() < -180 || lon.asReal() > 180) return fail("lon");
        wp.target = {lat.asReal(), lon.asReal()};
        const CborReader radius = w.find("radius");
        if (radius.valid() && !radius.isNull()) {
            if (!isNumber(radius) || radius.asReal() < 10 || radius.asReal() > 2000) return fail("radius");
            wp.radiusM = static_cast<float>(radius.asReal());
        }
        const CborReader ma = w.find("maxAttempts");
        if (ma.valid() && !ma.isNull()) {
            const int64_t n = ma.asInt(-1);
            if (n < 0 || n > 9999) return fail("maxAttempts");
            wp.maxAttempts = static_cast<uint16_t>(n);
        }
        const CborReader tw = w.find("timeWindow");
        if (tw.valid() && !tw.isNull()) {
            int16_t offFrom = 0, offTo = 0;
            if (tw.type() != CborType::Map ||
                !parseIsoTime(tw.find("from").asText(), wp.window.from, offFrom) ||
                !parseIsoTime(tw.find("to").asText(), wp.window.to, offTo) || wp.window.to < wp.window.from)
                return fail("timeWindow");
            wp.window.offsetMin = offFrom; // Anzeige in der Ortszeit der Planung
            wp.hasWindow = true;
        }
        const CborReader msg = w.find("messages");
        if (msg.valid() && !msg.isNull()) {
            if (msg.type() != CborType::Map) return fail("messages");
            if (!takeText(msg.find("start"), wp.messages.start, true, false)) return fail("messages.start");
            if (!takeText(msg.find("reached"), wp.messages.reached, true, false)) return fail("messages.reached");
            if (!takeText(msg.find("tooEarly"), wp.messages.tooEarly, true, false)) return fail("messages.tooEarly");
            if (!takeText(msg.find("tooLate"), wp.messages.tooLate, true, false)) return fail("messages.tooLate");
        }
    }
    out.count = static_cast<uint8_t>(wps.size());
    error.clear();
    return true;
}

std::string AdventureCodec::encode(const Adventure &a)
{
    CborWriter w;
    w.map(4);
    w.key("schema");
    w.uint(kSchema);
    w.key("title");
    w.text(a.title.view());
    w.key("settings");
    const Settings &s = a.settings;
    w.map(4 + (s.hasTimeFmt ? 1 : 0) + (s.hasDateFmt ? 1 : 0) + 1);
    w.key("language");
    w.text(kLangs[static_cast<unsigned>(s.language) % 5]);
    w.key("units");
    w.text(s.units == Units::Metric ? "metric" : "imperial");
    w.key("maxAttemptsTotal");
    if (s.maxAttemptsTotal) w.uint(s.maxAttemptsTotal);
    else w.null();
    w.key("rescueCode");
    if (s.rescueCode.empty()) w.null();
    else w.text(s.rescueCode.view());
    if (s.hasTimeFmt) {
        w.key("timeFmt");
        w.text(s.timeFmt == TimeFmt::H24 ? "h24" : "h12");
    }
    if (s.hasDateFmt) {
        w.key("dateFmt");
        w.text(s.dateFmt == DateFmt::Dmy ? "dmy" : s.dateFmt == DateFmt::Mdy ? "mdy" : "ymd");
    }
    w.key("autoNext");
    w.boolean(s.autoNext);
    w.key("waypoints");
    w.array(a.count);
    for (int i = 0; i < a.count; i++) {
        const Waypoint &wp = a.waypoints[i];
        w.map(7);
        w.key("title");
        w.text(wp.title.view());
        w.key("lat");
        w.real(wp.target.lat);
        w.key("lon");
        w.real(wp.target.lon);
        w.key("radius");
        w.real(wp.radiusM);
        w.key("maxAttempts");
        if (wp.maxAttempts) w.uint(wp.maxAttempts);
        else w.null();
        w.key("timeWindow");
        if (wp.hasWindow) {
            w.map(2);
            w.key("from");
            w.text(formatIsoTime(wp.window.from, wp.window.offsetMin));
            w.key("to");
            w.text(formatIsoTime(wp.window.to, wp.window.offsetMin));
        } else {
            w.null();
        }
        w.key("messages");
        w.map(4);
        auto msg = [&w](const char *k, const MessageText &t) {
            w.key(k);
            if (t.empty()) w.null();
            else w.text(t.view());
        };
        msg("start", wp.messages.start);
        msg("reached", wp.messages.reached);
        msg("tooEarly", wp.messages.tooEarly);
        msg("tooLate", wp.messages.tooLate);
    }
    return w.data();
}

} // namespace yarc
