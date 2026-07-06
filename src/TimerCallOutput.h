#pragma once

#include <Arduino.h>

/**
 * TimerCallOutput — non-blocking GPIO output driver for use with TimerCall.
 *
 * Typical use: call pulse() from a TimerCall callback to energise a bell,
 * relay, or buzzer for a fixed duration without blocking the scheduler loop.
 * Call update() once per loop() iteration so the driver can de-energise the
 * output when the pulse window expires.
 *
 * No platform-specific #ifdefs appear in this header; all differences between
 * ESP32 and ESP8266 are confined to TimerCallOutput.cpp.
 */
class TimerCallOutput {
public:
    /**
     * Initialise the output pin.
     *
     * @param pin       Arduino pin number to drive.
     * @param activeHigh true  → HIGH = active (default, suits most relays/buzzers
     *                           wired to VCC through the load).
     *                   false → LOW  = active (suits active-low relay modules).
     */
    void begin(uint8_t pin, bool activeHigh = true);

    /** Drive the pin to its active state immediately. */
    void on();

    /** Drive the pin to its inactive state immediately. */
    void off();

    /**
     * Drive the pin active for @p ms milliseconds, then go inactive.
     * Non-blocking: timing is handled by update(); never calls delay().
     *
     * Calling pulse() while a pulse is already running restarts the timer.
     *
     * @param ms  Pulse duration in milliseconds.
     */
    void pulse(unsigned long ms);

    /**
     * Service the output driver.  Must be called from loop() on every
     * iteration so that pulse() timeouts are honoured promptly.
     */
    void update();

    /** Returns true while the output is in its active state. */
    bool isActive() const;

private:
    uint8_t       _pin       = 0;
    bool          _activeHigh = true;

    /*
     * _active and _pulseEnd are written by pulse()/on()/off() (which may be
     * called from a TimerCall callback, itself invoked from loop()) and read
     * by update() also in loop().  On a single-core MCU this is safe without
     * atomics, but marking volatile prevents the compiler from caching the
     * values in registers across the loop() boundary.
     */
    volatile bool          _active    = false;
    volatile bool          _pulsing   = false;   // true while a timed pulse is pending
    volatile unsigned long _pulseEnd  = 0;
};
