/**
 * Minimal Arduino stub for native (host) unit-test builds.
 *
 * Provides just enough of the Arduino API surface that TimerCall.h and
 * TimerCall.cpp compile cleanly under a standard C++11 host toolchain
 * without the ESP-IDF / Arduino framework headers.
 *
 * This file is intentionally NOT a complete Arduino emulation — it only
 * covers the symbols actually referenced by the TimerCall library.
 */
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <atomic>
#include <chrono>

/* ------------------------------------------------------------------ */
/* IRAM_ATTR — no-op on host                                           */
/* ------------------------------------------------------------------ */
#ifndef IRAM_ATTR
#  define IRAM_ATTR
#endif

/* ------------------------------------------------------------------ */
/* Arduino String — thin wrapper around std::string                    */
/* ------------------------------------------------------------------ */
class String : public std::string {
public:
    String() = default;
    String(const char* s)       : std::string(s ? s : "") {}
    String(const std::string& s): std::string(s) {}
    String(int v)               : std::string(std::to_string(v)) {}
    String(unsigned long v)     : std::string(std::to_string(v)) {}
    String(double v)            : std::string(std::to_string(v)) {}

    /* Arduino-style concatenation via operator+ */
    String operator+(const String& rhs) const {
        return String(static_cast<const std::string&>(*this) +
                      static_cast<const std::string&>(rhs));
    }
    String operator+(const char* rhs) const {
        return String(static_cast<const std::string&>(*this) + rhs);
    }
};

/* ------------------------------------------------------------------ */
/* millis() — returns milliseconds since program start                 */
/* ------------------------------------------------------------------ */
inline unsigned long millis() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    return static_cast<unsigned long>(
        duration_cast<milliseconds>(steady_clock::now() - start).count());
}
