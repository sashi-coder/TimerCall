/**
 * test_volatile_tick — native unit test for TimerCall ISR/main-loop
 * volatile correctness.
 *
 * Regression being tested
 * -----------------------
 * TimerCall maintains a volatile tick counter (tickCount) that is
 * incremented by onTimerISR() and read by loop().  If the volatile
 * qualifier is removed, the compiler is free (under -O2) to hoist the
 * read of tickCount out of the polling loop and cache it in a register.
 * The main thread then spins forever on the stale cached value, never
 * observing the increments made by the ISR thread — reproducing the
 * "All tasks ran every tick(big bug!)" class of defect noted in the
 * v0.3.0 changelog.
 *
 * Test strategy
 * -------------
 * 1. A background thread ("ISR thread") calls tc.onTimerISR() N times,
 *    sleeping 1 ms between each call, simulating a 1 kHz hardware timer.
 * 2. The main thread polls tc.tickCount in a tight loop, counting how
 *    many distinct values it observes.
 * 3. After the ISR thread finishes, the test asserts that the main thread
 *    observed EVERY increment (i.e. saw all N distinct tick values).
 *    If tickCount were not volatile, the compiler could cache the initial
 *    value and the observed count would be 1 (or 0), causing the assert
 *    to fail.
 *
 * Build / run
 * -----------
 *   pio test -e native
 *
 * The test is compiled with -O2 (matching the embedded targets) so that
 * the optimizer has every opportunity to expose the missing-volatile bug.
 */

#include <unity.h>

#include <atomic>
#include <chrono>
#include <thread>

/* Pull in the library under test.
 * The native build adds test/stubs/ to the include path so that
 * #include "Arduino.h" resolves to our minimal host stub. */
#include "TimerCall.h"

/* ------------------------------------------------------------------ */
/* Constants                                                           */
/* ------------------------------------------------------------------ */

/** Number of ISR ticks the background thread will fire. */
static constexpr int ISR_TICK_COUNT = 50;

/** Milliseconds between simulated ISR ticks. */
static constexpr int ISR_PERIOD_MS = 2;

/**
 * Maximum wall-clock time (ms) the main thread is allowed to wait for
 * all ticks to arrive.  Set generously to avoid false failures on slow
 * CI machines.
 */
static constexpr int POLL_TIMEOUT_MS = (ISR_TICK_COUNT * ISR_PERIOD_MS) + 500;

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

/** Millisecond wall-clock helper (independent of the stub millis()). */
static long now_ms() {
    using namespace std::chrono;
    static const auto t0 = steady_clock::now();
    return duration_cast<milliseconds>(steady_clock::now() - t0).count();
}

/* ------------------------------------------------------------------ */
/* Test: every ISR tick must be observed by the polling loop           */
/* ------------------------------------------------------------------ */

/**
 * Verify that the main thread observes every increment made by the
 * simulated ISR thread.
 *
 * Pass condition  : observed_ticks == ISR_TICK_COUNT
 * Fail condition  : observed_ticks < ISR_TICK_COUNT  (stale cache)
 *                   or timeout (infinite spin on cached value)
 */
void test_all_isr_ticks_observed(void) {

    TimerCall tc;

    /* Initialise the object so tickCount / eventPending are in a known
     * state.  start() calls restart() which seeds tickCount = millis(). */
    tc.start();

    /* Record the baseline tick value after start() so we can count
     * increments relative to it. */
    unsigned long baseline = tc.tickCount;

    /* ---- ISR thread ------------------------------------------------ */
    /* Fires onTimerISR() ISR_TICK_COUNT times, 1 tick per ISR_PERIOD_MS. */
    std::thread isr_thread([&tc]() {
        for (int i = 0; i < ISR_TICK_COUNT; ++i) {
            std::this_thread::sleep_for(
                std::chrono::milliseconds(ISR_PERIOD_MS));
            tc.onTimerISR();   /* simulates hardware timer interrupt */
        }
    });

    /* ---- Main-loop polling ----------------------------------------- */
    /*
     * Poll tickCount in a tight loop, counting how many distinct values
     * we observe.  Because tickCount is volatile, the compiler MUST
     * re-read it from memory on every iteration; it cannot cache the
     * value in a register.
     *
     * If volatile were missing, an optimising compiler could transform
     * this loop into:
     *
     *   unsigned long cached = tc.tickCount;   // one load
     *   while (cached == baseline) { }         // infinite spin
     *
     * causing the test to hang (caught by the timeout) or to report
     * fewer observed ticks than ISR_TICK_COUNT.
     */
    unsigned long last_seen   = baseline;
    int           observed    = 0;
    long          deadline_ms = now_ms() + POLL_TIMEOUT_MS;

    while (observed < ISR_TICK_COUNT && now_ms() < deadline_ms) {
        /* volatile read — must not be hoisted out of the loop */
        unsigned long current = tc.tickCount;
        if (current != last_seen) {
            /* A new tick arrived; count every step (handles >1 increment
             * between polls, though with ISR_PERIOD_MS > 0 that is rare). */
            observed  += static_cast<int>(current - last_seen);
            last_seen  = current;
        }
    }

    isr_thread.join();

    /* Every ISR tick must have been observed. */
    TEST_ASSERT_EQUAL_MESSAGE(
        ISR_TICK_COUNT, observed,
        "Main thread did not observe all ISR tick increments. "
        "tickCount is likely not declared volatile, allowing the "
        "compiler to cache a stale value in a register under -O2.");
}

/* ------------------------------------------------------------------ */
/* Test: eventPending flag is also volatile                            */
/* ------------------------------------------------------------------ */

/**
 * Verify that the eventPending flag written by onTimerISR() is visible
 * to the main thread without requiring an explicit memory barrier.
 *
 * This catches the second ISR-shared variable that must be volatile.
 */
void test_event_pending_flag_observed(void) {

    TimerCall tc;
    tc.start();

    /* Confirm flag starts clear. */
    TEST_ASSERT_FALSE_MESSAGE(
        tc.eventPending,
        "eventPending should be false immediately after start().");

    /* Fire one simulated ISR tick from a background thread. */
    std::thread isr_thread([&tc]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        tc.onTimerISR();
    });

    /* Poll until the flag is set or we time out. */
    long deadline_ms = now_ms() + 200;   /* 200 ms is more than enough */
    bool flag_seen   = false;

    while (now_ms() < deadline_ms) {
        /* volatile read — compiler must not cache this */
        if (tc.eventPending) {
            flag_seen = true;
            break;
        }
    }

    isr_thread.join();

    TEST_ASSERT_TRUE_MESSAGE(
        flag_seen,
        "Main thread never observed eventPending == true after onTimerISR(). "
        "eventPending is likely not declared volatile.");
}

/* ------------------------------------------------------------------ */
/* Unity boilerplate                                                   */
/* ------------------------------------------------------------------ */

void setUp(void)    {}
void tearDown(void) {}

int main(int /*argc*/, char** /*argv*/) {
    UNITY_BEGIN();
    RUN_TEST(test_all_isr_ticks_observed);
    RUN_TEST(test_event_pending_flag_observed);
    return UNITY_END();
}
