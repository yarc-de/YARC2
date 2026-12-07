/**
 * @file    mini_test.hpp
 * @brief   Kleinstes Testgerüst für die Mac-Tests (ohne Exceptions, ohne Abhängigkeiten).
 * @layer   Test (läuft auf dem Mac, nicht auf der Box)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * TEST(name) { … } legt einen Testfall an. CHECK(cond) und CHECK_EQ(a, b)
 * melden Fehler mit Datei und Zeile und laufen weiter. CHECK_NEAR für Kommazahlen.
 */
#pragma once
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

namespace minitest {

struct Case {
    const char *name;
    void (*fn)();
};

/** Alle Testfälle, gefüllt durch statische Registrierung. */
inline std::vector<Case> &cases()
{
    static std::vector<Case> c;
    return c;
}

/** Fehlerzähler des laufenden Tests. */
inline int &failures()
{
    static int f = 0;
    return f;
}

struct Registrar {
    Registrar(const char *name, void (*fn)()) { cases().push_back({name, fn}); }
};

/** Wert für Fehlermeldungen als Text. */
template <typename T>
std::string show(const T &v)
{
    std::ostringstream s;
    if constexpr (std::is_enum_v<T>) s << static_cast<long long>(v);
    else s << v;
    return s.str();
}

inline void fail(const char *file, int line, const std::string &msg)
{
    std::printf("  FEHLER %s:%d: %s\n", file, line, msg.c_str());
    failures()++;
}

} // namespace minitest

#define TEST(name)                                                         \
    static void name();                                                    \
    static minitest::Registrar reg_##name(#name, name);                    \
    static void name()

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) minitest::fail(__FILE__, __LINE__, #cond);            \
    } while (0)

#define CHECK_EQ(a, b)                                                     \
    do {                                                                   \
        const auto va_ = (a);                                              \
        const auto vb_ = (b);                                              \
        if (!(va_ == vb_))                                                 \
            minitest::fail(__FILE__, __LINE__,                             \
                           std::string(#a " == " #b ": '") + minitest::show(va_) + "' != '" + minitest::show(vb_) + "'"); \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                              \
    do {                                                                   \
        const double va_ = (a), vb_ = (b);                                 \
        if (std::fabs(va_ - vb_) > (tol))                                  \
            minitest::fail(__FILE__, __LINE__,                             \
                           std::string(#a " ≈ " #b ": ") + minitest::show(va_) + " vs " + minitest::show(vb_)); \
    } while (0)
