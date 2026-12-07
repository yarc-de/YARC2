/**
 * @file    nmea_parser.cpp
 * @brief   Auswertung der NMEA-Sätze, siehe nmea_parser.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "nmea_parser.hpp"

#include <cstdlib>
#include <cstring>

namespace yarc {

namespace {

/** Prüfsumme: XOR aller Zeichen zwischen '$' und '*'. */
bool checksumOk(const char *s)
{
    if (s[0] != '$') return false;
    const char *star = std::strchr(s, '*');
    if (!star || std::strlen(star) < 3) return false;
    uint8_t cs = 0;
    for (const char *p = s + 1; p < star; p++) cs ^= static_cast<uint8_t>(*p);
    return cs == static_cast<uint8_t>(std::strtol(star + 1, nullptr, 16));
}

/** Felder an Kommas trennen (im Puffer), leere Felder bleiben "". @return Anzahl */
int split(char *s, char **f, int n)
{
    if (char *star = std::strchr(s, '*')) *star = '\0';
    int k = 0;
    f[k++] = s;
    for (char *p = s; *p && k < n; p++) {
        if (*p == ',') {
            *p = '\0';
            f[k++] = p + 1;
        }
    }
    return k;
}

/** NMEA-Koordinate „ddmm.mmmm“ + Halbkugel in Grad. */
double degrees(const char *v, const char *hemi)
{
    const double x = std::atof(v);
    const int deg = static_cast<int>(x / 100);
    double d = deg + (x - deg * 100) / 60.0;
    if (*hemi == 'S' || *hemi == 'W') d = -d;
    return d;
}

/** Zwei Ziffern ab p als Zahl. */
int two(const char *p) { return (p[0] - '0') * 10 + (p[1] - '0'); }

} // namespace

bool NmeaParser::feed(char c)
{
    if (c == '$') len_ = 0; // Satzanfang: Rest einer kaputten Zeile verwerfen
    if (c == '\r' || c == '\n') {
        bool gga = false;
        if (len_ > 6) {
            buf_[len_] = '\0';
            gga = line(buf_);
        }
        len_ = 0;
        return gga;
    }
    if (len_ < kMaxLine) buf_[len_++] = c;
    else len_ = 0; // zu lang: kein gültiger Satz
    return false;
}

bool NmeaParser::line(char *s)
{
    if (!checksumOk(s)) {
        if (s[0] == '$') checksumErrors_++;
        return false;
    }
    sentences_++;
    char *f[24];
    const int n = split(s, f, 24);
    if (std::strlen(f[0]) < 6) return false;
    const char *type = f[0] + 3; // Talker (GP/GN/GL) überspringen

    if (!std::strcmp(type, "RMC") && n >= 10) {
        // Zeit hhmmss(.ss) in f[1], Status in f[2], Datum ddmmyy in f[9]
        rmcValid_ = false;
        if (*f[2] == 'A' && std::strlen(f[1]) >= 6 && std::strlen(f[9]) >= 6) {
            const CivilTime c{2000 + two(f[9] + 4), two(f[9] + 2), two(f[9]),
                              two(f[1]), two(f[1] + 2), two(f[1] + 4)};
            rmcTime_ = toUtc(c);
            rmcValid_ = true;
        }
        return false;
    }
    if (!std::strcmp(type, "GSA") && n >= 3) {
        fix_.fix3d = std::atoi(f[2]) == 3;
        return false;
    }
    if (!std::strcmp(type, "GGA") && n >= 10) {
        const int quality = std::atoi(f[6]);
        fix_.satellites = static_cast<uint8_t>(std::atoi(f[7]));
        fix_.hdop = *f[8] ? static_cast<float>(std::atof(f[8])) : 99.9f;
        fix_.valid = quality > 0 && *f[2] && *f[4];
        if (fix_.valid) fix_.pos = {degrees(f[2], f[3]), degrees(f[4], f[5])};
        else fix_.fix3d = false; // ohne Fix gilt auch der letzte GSA-Stand nicht mehr
        // Uhrzeit aus RMC derselben Sekunde (RMC kommt beim NEO-6M vor GGA)
        fix_.hasTime = rmcValid_;
        fix_.time = rmcTime_;
        return true;
    }
    return false;
}

} // namespace yarc
