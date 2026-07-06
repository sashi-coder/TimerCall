/**
 * bell_output.cpp — TimerCallOutput usage example
 *
 * Demonstrates how to use TimerCallOutput with TimerCall to pulse a physical
 * bell, relay, or buzzer for 500 ms whenever a scheduled event fires, without
 * ever blocking the scheduler loop with delay().
 *
 * Hardware assumed:
 *   - Bell/relay/buzzer connected between GPIO 2 and GND, driven active-HIGH
 *     (i.e. the load is energised when the pin is HIGH).  Adjust BELL_PIN and
 *     the activeHigh argument to begin() for your wiring.
 *
 * Build environments (see platformio.ini):
 *   pio run -e bell_esp32s3box
 *   pio run -e bell_esp32dev
 *   pio run -e bell_esp12e
 */

#include <Arduino.h>
#include "TimerCall.h"
#include "TimerCallOutput.h"

// ── Configuration ────────────────────────────────────────────────────────────

// GPIO pin wired to the bell/relay/buzzer.
// GPIO 2 is available on all three target boards; change as needed.
static const uint8_t BELL_PIN = 2;

// How long to energise the output each time the event fires (milliseconds).
static const unsigned long BELL_PULSE_MS = 500UL;

// How often the bell event fires (milliseconds).
static const unsigned long BELL_INTERVAL_MS = 5000UL;

// ── Globals ───────────────────────────────────────────────────────────────────

TimerCall        tc;
TimerCallOutput  bell;

// ── Callbacks ─────────────────────────────────────────────────────────────────

/**
 * bellCallback — called by TimerCall every BELL_INTERVAL_MS milliseconds.
 *
 * pulse() drives the pin active and records the expiry time; it returns
 * immediately without blocking.  The actual de-energisation happens inside
 * bell.update() on the next loop() iteration after the pulse window expires.
 */
void bellCallback() {
    Serial.println("[bell] event fired — pulsing bell for 500 ms");
    bell.pulse(BELL_PULSE_MS);
}

/**
 * statusCallback — prints the output state periodically so you can verify
 * the non-blocking behaviour in the serial monitor.
 */
void statusCallback() {
    Serial.print("[status] bell active=");
    Serial.println(bell.isActive() ? "YES" : "no");
}

// ── Arduino entry points ──────────────────────────────────────────────────────

void setup() {
    Serial.begin(74880);
    Serial.println("[bell_output] setup start");

    // Initialise the output driver: configure pin as OUTPUT and drive it to
    // its inactive (LOW) state before the first event fires.
    bell.begin(BELL_PIN, /*activeHigh=*/true);

    // Register the bell callback — fires every BELL_INTERVAL_MS.
    tc.add(bellCallback, "bell", BELL_INTERVAL_MS);

    // Register a status reporter so the serial monitor shows activity.
    tc.add(statusCallback, "status", 1000UL);

    tc.start();
    Serial.println("[bell_output] setup end — waiting for first event");
}

void loop() {
    // ① Let TimerCall fire any due callbacks (including bellCallback).
    tc.loop();

    // ② Service the output driver so pulse() timeouts are honoured.
    //    This is the only place update() needs to be called; no delay() here.
    bell.update();
}
