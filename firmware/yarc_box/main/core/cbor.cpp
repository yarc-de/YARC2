/**
 * @file    cbor.cpp
 * @brief   Kleines CBOR, siehe cbor.hpp.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "cbor.hpp"

#include <cmath>
#include <cstring>

namespace yarc {

namespace {
constexpr int kMaxDepth = 16; // Verschachtelung begrenzen (Stack, kaputte Daten)

/** n Byte big-endian lesen. */
uint64_t be(const uint8_t *p, int n)
{
    uint64_t v = 0;
    for (int i = 0; i < n; i++) v = (v << 8) | p[i];
    return v;
}

/** Half-Float (IEEE 754 binary16) nach double. */
double halfToDouble(uint16_t h)
{
    const int exp = (h >> 10) & 0x1F;
    const int mant = h & 0x3FF;
    double v;
    if (exp == 0) v = std::ldexp(mant, -24);
    else if (exp != 31) v = std::ldexp(mant + 1024, exp - 25);
    else v = mant == 0 ? INFINITY : NAN;
    return (h & 0x8000) ? -v : v;
}
} // namespace

// ── Schreiben ───────────────────────────────────────────────────────────────

void CborWriter::head(int major, uint64_t arg)
{
    const char m = static_cast<char>(major << 5);
    auto putBe = [this](uint64_t v, int n) {
        for (int i = n - 1; i >= 0; i--) buf_ += static_cast<char>((v >> (i * 8)) & 0xFF);
    };
    if (arg < 24) {
        buf_ += static_cast<char>(m | static_cast<char>(arg));
    } else if (arg <= 0xFF) {
        buf_ += static_cast<char>(m | 24);
        putBe(arg, 1);
    } else if (arg <= 0xFFFF) {
        buf_ += static_cast<char>(m | 25);
        putBe(arg, 2);
    } else if (arg <= 0xFFFFFFFFu) {
        buf_ += static_cast<char>(m | 26);
        putBe(arg, 4);
    } else {
        buf_ += static_cast<char>(m | 27);
        putBe(arg, 8);
    }
}

void CborWriter::text(std::string_view s)
{
    head(3, s.size());
    buf_.append(s.data(), s.size());
}

void CborWriter::sint(int64_t v)
{
    if (v >= 0) head(0, static_cast<uint64_t>(v));
    else head(1, static_cast<uint64_t>(-1 - v)); // CBOR: -1 - n
}

void CborWriter::real(double v)
{
    buf_ += static_cast<char>(0xFB);
    uint64_t bits;
    std::memcpy(&bits, &v, 8);
    for (int i = 7; i >= 0; i--) buf_ += static_cast<char>((bits >> (i * 8)) & 0xFF);
}

void CborWriter::bytes(const void *data, size_t len)
{
    head(2, len);
    buf_.append(static_cast<const char *>(data), len);
}

// ── Lesen ───────────────────────────────────────────────────────────────────

const uint8_t *CborReader::readHead(const uint8_t *p, const uint8_t *end, int &major, int &info, uint64_t &arg)
{
    if (!p || p >= end) return nullptr;
    major = *p >> 5;
    info = *p & 0x1F;
    p++;
    if (info < 24) {
        arg = static_cast<uint64_t>(info);
        return p;
    }
    if (info > 27) return nullptr; // 28–30 reserviert, 31 = unbestimmte Länge (nicht unterstützt)
    const int n = 1 << (info - 24); // 1, 2, 4, 8 Byte
    if (end - p < n) return nullptr;
    arg = be(p, n);
    return p + n;
}

CborReader::CborReader(const void *data, size_t len)
    : CborReader(static_cast<const uint8_t *>(data), static_cast<const uint8_t *>(data) + len)
{
}

CborReader::CborReader(const uint8_t *p, const uint8_t *end) : p_(p), end_(end)
{
    int major = 0;
    body_ = readHead(p, end, major, info_, arg_);
    if (!body_ || !skip(p, end, 0)) { // Element muss vollständig im Puffer liegen
        type_ = CborType::Invalid;
        return;
    }
    switch (major) {
    case 0: type_ = CborType::Uint; break;
    case 1: type_ = CborType::Nint; break;
    case 2: type_ = CborType::Bytes; break;
    case 3: type_ = CborType::Text; break;
    case 4: type_ = CborType::Array; break;
    case 5: type_ = CborType::Map; break;
    case 7:
        if (info_ == 20) type_ = CborType::False;
        else if (info_ == 21) type_ = CborType::True;
        else if (info_ == 22) type_ = CborType::Null;
        else if (info_ >= 25 && info_ <= 27) type_ = CborType::Real;
        else type_ = CborType::Invalid;
        break;
    default: type_ = CborType::Invalid; break; // 6 = Tags (nicht unterstützt)
    }
}

const uint8_t *CborReader::skip(const uint8_t *p, const uint8_t *end, int depth)
{
    if (depth > kMaxDepth) return nullptr;
    int major = 0, info = 0;
    uint64_t arg = 0;
    p = readHead(p, end, major, info, arg);
    if (!p) return nullptr;
    switch (major) {
    case 0:
    case 1:
        return p;
    case 2:
    case 3:
        if (arg > static_cast<uint64_t>(end - p)) return nullptr;
        return p + arg;
    case 4:
    case 5: {
        const uint64_t items = major == 5 ? arg * 2 : arg;
        if (items > static_cast<uint64_t>(end - p)) return nullptr; // jedes Element hat ≥ 1 Byte
        for (uint64_t i = 0; i < items && p; i++) p = skip(p, end, depth + 1);
        return p;
    }
    case 7:
        return (info <= 27) ? p : nullptr; // einfache Werte und Kommazahlen: Kopf genügt
    default:
        return nullptr;
    }
}

size_t CborReader::encodedSize() const
{
    if (!valid()) return 0;
    const uint8_t *e = skip(p_, end_, 0);
    return e ? static_cast<size_t>(e - p_) : 0;
}

CborReader CborReader::at(size_t i) const
{
    if (type_ != CborType::Array || i >= arg_) return {};
    const uint8_t *q = body_;
    for (size_t k = 0; k < i && q; k++) q = skip(q, end_, 1);
    return q ? CborReader(q, end_) : CborReader{};
}

bool CborReader::entry(size_t i, CborReader &key, CborReader &value) const
{
    if (type_ != CborType::Map || i >= arg_) return false;
    const uint8_t *q = body_;
    for (size_t k = 0; k < i * 2 && q; k++) q = skip(q, end_, 1);
    if (!q) return false;
    key = CborReader(q, end_);
    const uint8_t *v = skip(q, end_, 1);
    if (!v) return false;
    value = CborReader(v, end_);
    return key.valid() && value.valid();
}

CborReader CborReader::find(std::string_view k) const
{
    if (type_ != CborType::Map) return {};
    const uint8_t *q = body_;
    for (uint64_t i = 0; i < arg_ && q; i++) {
        const CborReader key(q, end_);
        q = skip(q, end_, 1); // hinter den Schlüssel
        if (!q) return {};
        if (key.type() == CborType::Text && key.asText() == k) return CborReader(q, end_);
        q = skip(q, end_, 1); // hinter den Wert
    }
    return {};
}

int64_t CborReader::asInt(int64_t fallback) const
{
    if (type_ == CborType::Uint) return arg_ > static_cast<uint64_t>(INT64_MAX) ? fallback : static_cast<int64_t>(arg_);
    if (type_ == CborType::Nint) return arg_ > static_cast<uint64_t>(INT64_MAX) ? fallback : -1 - static_cast<int64_t>(arg_);
    if (type_ == CborType::Real) return static_cast<int64_t>(std::llround(asReal()));
    return fallback;
}

double CborReader::asReal(double fallback) const
{
    if (type_ == CborType::Uint || type_ == CborType::Nint) return static_cast<double>(asInt());
    if (type_ != CborType::Real) return fallback;
    if (info_ == 25) return halfToDouble(static_cast<uint16_t>(arg_));
    if (info_ == 26) {
        const uint32_t bits = static_cast<uint32_t>(arg_);
        float f;
        std::memcpy(&f, &bits, 4);
        return f;
    }
    double d;
    std::memcpy(&d, &arg_, 8); // arg_ enthält die 8 Byte schon in richtiger Reihenfolge
    return d;
}

bool CborReader::asBool(bool fallback) const
{
    if (type_ == CborType::True) return true;
    if (type_ == CborType::False) return false;
    return fallback;
}

std::string_view CborReader::asText(std::string_view fallback) const
{
    if (type_ != CborType::Text) return fallback;
    return {reinterpret_cast<const char *>(body_), static_cast<size_t>(arg_)};
}

std::string_view CborReader::asBytes() const
{
    if (type_ != CborType::Bytes) return {};
    return {reinterpret_cast<const char *>(body_), static_cast<size_t>(arg_)};
}

} // namespace yarc
