/**
 * test/native/test_timer_overflow.c
 *
 * Host-native, framework-independent test for TIMERCALL-LLR-0007:
 *
 *   "The software SHALL compute elapsed time between the last-fired
 *    timestamp and the current tick using unsigned wraparound-safe
 *    arithmetic, such that a task's due-check is correct even when the
 *    underlying millis()-style counter overflows from 0xFFFFFFFF back
 *    to 0x00000000, for any interval up to 2^31-1 ms."
 *
 * This test directly includes src/timercall_time.h (no Arduino.h, no
 * HAL) and exercises timercall_elapsed()/timercall_is_due() at, before,
 * and after the 32-bit rollover boundary, plus normal non-overflow
 * cases.
 *
 * Build & run:
 *   gcc -std=c11 -Wall -Wextra -Wno-unused-parameter \
 *       -o /tmp/test_timer_overflow test/native/test_timer_overflow.c
 *   /tmp/test_timer_overflow
 */

#include <stdio.h>
#include <stdlib.h>

#include "../../src/timercall_time.h"

static int g_failures = 0;

#define CHECK(cond, msg)                                                     \
    do {                                                                     \
        if (!(cond)) {                                                      \
            fprintf(stderr, "ASSERTION FAILED: %s (%s:%d)\n", (msg),         \
                    __FILE__, __LINE__);                                    \
            g_failures++;                                                   \
        }                                                                    \
    } while (0)

static void test_elapsed_normal_case(void)
{
    /* No wraparound: straightforward subtraction. */
    CHECK(timercall_elapsed(1000u, 900u) == 100u, "elapsed(1000,900)==100");
    CHECK(timercall_elapsed(500u, 500u) == 0u, "elapsed(500,500)==0");
    CHECK(timercall_elapsed(5000u, 0u) == 5000u, "elapsed(5000,0)==5000");
}

static void test_elapsed_wraparound_case(void)
{
    /* last is close to UINT32_MAX, now has wrapped to a small value. */

    /* last = 0xFFFFFFFF (max), now = 0 -> elapsed should be 1 */
    CHECK(timercall_elapsed(0x00000000u, 0xFFFFFFFFu) == 1u,
          "elapsed across full wrap == 1");

    /* last = 0xFFFFFFF0, now = 0x00000005
       true elapsed = (0x100000000 - 0xFFFFFFF0) + 0x5 = 16 + 5 = 21 */
    CHECK(timercall_elapsed(0x00000005u, 0xFFFFFFF0u) == 21u,
          "elapsed across wrap == 21");

    /* Exactly at the boundary: last = 0xFFFFFFFF, now = 0xFFFFFFFF -> 0 */
    CHECK(timercall_elapsed(0xFFFFFFFFu, 0xFFFFFFFFu) == 0u,
          "elapsed at boundary with no movement == 0");

    /* One tick before wraparound: last = 0xFFFFFFFE, now = 0xFFFFFFFF -> 1 */
    CHECK(timercall_elapsed(0xFFFFFFFFu, 0xFFFFFFFEu) == 1u,
          "elapsed one tick before wrap == 1");
}

static void test_is_due_normal_case(void)
{
    /* interval = 1000, last = 0, now = 999 -> not due yet */
    CHECK(timercall_is_due(999u, 0u, 1000u) == false,
          "not due before interval elapses");

    /* interval = 1000, last = 0, now = 1000 -> due (>=) */
    CHECK(timercall_is_due(1000u, 0u, 1000u) == true,
          "due exactly at interval boundary");

    /* interval = 1000, last = 0, now = 1500 -> due */
    CHECK(timercall_is_due(1500u, 0u, 1000u) == true,
          "due after interval elapses");
}

static void test_is_due_wraparound_case(void)
{
    /* Task last fired near the top of the 32-bit range, counter wraps to
       a small value; the task should still correctly become due once
       `interval` ms have really passed, and not spuriously fire before
       that or refuse to fire because of the raw numeric decrease. */

    uint32_t last = 0xFFFFFFF0u; /* fired shortly before wraparound */
    uint32_t interval = 20u;

    /* Only 16 ms until wrap + 4 ms after = 20 ms elapsed -> due */
    CHECK(timercall_is_due(0x00000004u, last, interval) == true,
          "due right at wraparound boundary (elapsed == interval)");

    /* Only 16 ms until wrap + 3 ms after = 19 ms elapsed -> not yet due */
    CHECK(timercall_is_due(0x00000003u, last, interval) == false,
          "not due just before wraparound boundary is reached");

    /* Well past the wraparound point -> due */
    CHECK(timercall_is_due(0x00000100u, last, interval) == true,
          "due well after wraparound");

    /* Task fired at the very last tick before overflow (0xFFFFFFFF),
       counter wraps to 0: exactly 1 ms has elapsed. */
    CHECK(timercall_is_due(0x00000000u, 0xFFFFFFFFu, 1u) == true,
          "due 1ms after firing at the max tick just before overflow");
    CHECK(timercall_is_due(0x00000000u, 0xFFFFFFFFu, 2u) == false,
          "not due yet if interval requires 2ms and only 1ms passed across wrap");

    /* Long interval up to just under 2^31-1 across a wraparound. */
    uint32_t long_interval = 0x7FFFFFFFu; /* 2^31 - 1 */
    uint32_t long_last = 0xFFFFFFFFu - (long_interval / 2u);
    uint32_t long_now = (uint32_t)(long_last + long_interval); /* wraps */
    CHECK(timercall_is_due(long_now, long_last, long_interval) == true,
          "due for large interval spanning a wraparound");
}

int main(void)
{
    test_elapsed_normal_case();
    test_elapsed_wraparound_case();
    test_is_due_normal_case();
    test_is_due_wraparound_case();

    if (g_failures == 0) {
        printf("ALL TESTS PASSED (TIMERCALL-LLR-0007)\n");
        return EXIT_SUCCESS;
    }

    fprintf(stderr, "%d TEST(S) FAILED\n", g_failures);
    return EXIT_FAILURE;
}
