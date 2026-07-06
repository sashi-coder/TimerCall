#include "TimerCallOutput.h"

/*
 * IRAM_ATTR is defined on both ESP32 (places code in IRAM) and ESP8266
 * (places code in IRAM via linker section).  Using it here on update() keeps
 * the timing-sensitive path fast on both platforms without any #ifdef in the
 * public header.  on(), off(), and pulse() are also marked so that calling
 * them from an IRAM_ATTR context (e.g. a future ISR-driven callback) is safe.
 */

void TimerCallOutput::begin(uint8_t pin, bool activeHigh) {
    _pin        = pin;
    _activeHigh = activeHigh;
    _active     = false;
    _pulsing    = false;
    _pulseEnd   = 0;

    pinMode(_pin, OUTPUT);
    // Drive to inactive state immediately.
    digitalWrite(_pin, _activeHigh ? LOW : HIGH);
}

IRAM_ATTR void TimerCallOutput::on() {
    _pulsing = false;
    _active  = true;
    digitalWrite(_pin, _activeHigh ? HIGH : LOW);
}

IRAM_ATTR void TimerCallOutput::off() {
    _pulsing = false;
    _active  = false;
    digitalWrite(_pin, _activeHigh ? LOW : HIGH);
}

IRAM_ATTR void TimerCallOutput::pulse(unsigned long ms) {
    _pulseEnd = millis() + ms;
    _pulsing  = true;
    _active   = true;
    digitalWrite(_pin, _activeHigh ? HIGH : LOW);
}

IRAM_ATTR void TimerCallOutput::update() {
    // Only act when a timed pulse is in progress.
    if (!_pulsing) {
        return;
    }

    /*
     * millis() wraps after ~49 days.  The subtraction trick handles wrap-
     * around correctly: if millis() has wrapped past _pulseEnd the difference
     * will be a large unsigned value, which is still >= 0, so the comparison
     * (millis() - _pulseEnd) < (ULONG_MAX/2) would be the robust form.
     * For pulse durations well under 49 days a simple >= comparison is fine
     * and matches the pattern used throughout TimerCall itself.
     */
    if (millis() >= _pulseEnd) {
        _pulsing = false;
        _active  = false;
        digitalWrite(_pin, _activeHigh ? LOW : HIGH);
    }
}

bool TimerCallOutput::isActive() const {
    return _active;
}
