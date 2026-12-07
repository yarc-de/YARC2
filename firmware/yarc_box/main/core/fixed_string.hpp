/**
 * @file    fixed_string.hpp
 * @brief   Zeichenkette mit fester Puffergröße (UTF-8), ohne Heap.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Für Texte des Abenteuers: Firmware-Konzept 1 verlangt im Betrieb keine
 * dynamischen Container. Zu lange Eingaben werden an einer UTF-8-Zeichengrenze
 * gekürzt, damit nie ein halbes Zeichen im Puffer steht.
 */
#pragma once
#include <cstddef>
#include <cstring>
#include <string_view>

namespace yarc {

/**
 * @brief Nullterminierte Zeichenkette mit Platz für höchstens N - 1 Bytes.
 * @tparam N Puffergröße in Bytes inklusive Nullbyte
 */
template <size_t N>
class FixedString {
    static_assert(N >= 2, "FixedString braucht Platz für mindestens ein Zeichen");

public:
    FixedString() { buf_[0] = '\0'; }
    FixedString(std::string_view s) { assign(s); } // NOLINT: implizit gewollt

    /**
     * @brief Inhalt ersetzen.
     * @param s neuer Text. Was nicht passt, wird abgeschnitten (an einer Zeichengrenze).
     * @return true, wenn alles gepasst hat
     */
    bool assign(std::string_view s)
    {
        size_t n = s.size() < N - 1 ? s.size() : N - 1;
        // Nicht mitten in einer UTF-8-Folge abschneiden: Folgebytes (10xxxxxx)
        // am Schnitt zurücknehmen, dann auch das Startbyte der Folge.
        if (n < s.size()) {
            while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) n--;
        }
        std::memcpy(buf_, s.data(), n);
        buf_[n] = '\0';
        len_ = n;
        return n == s.size();
    }

    const char *c_str() const { return buf_; }
    std::string_view view() const { return {buf_, len_}; }
    size_t size() const { return len_; }
    bool empty() const { return len_ == 0; }
    static constexpr size_t capacity() { return N - 1; }

private:
    char buf_[N];
    size_t len_ = 0;
};

} // namespace yarc
