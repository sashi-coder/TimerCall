/**
 * timercall_time.h
 *
 * Pure, framework-independent timing helpers for TimerCall.
 *
 * Implements TIMERCALL-LLR-0007:
 *   "The software SHALL compute elapsed time between the last-fired
 *    timestamp and the current tick using unsigned wraparound-safe
 *    arithmetic, such that a task's due-check is correct even when the
 *    underlying millis()-style counter overflows from 0xFFFFFFFF back
 *    to 0x00000000, for any interval up to 2^31-1 ms."
 *
 * This header intentionally has NO dependency on Arduino.h or any
 * vendor HAL so it can be compiled and unit tested on the host
 * toolchain (see test/native/test_timer_overflow.c).
 *
 * Wraparound safety rationale:
 *   `now` and `last` are both taken from an unsigned 32-bit millisecond
 *   counter that wraps every ~49.7 days. Unsigned subtraction in C/C++
 *   is defined modulo 2^32, so `(uint32_t)(now - last)` always yields
 *   the correct forward elapsed time regardless of whether `now` has
 *   wrapped past `last`, as long as the true elapsed time does not
 *   exceed 2^32-1 ms (and callers should keep intervals <= 2^31-1 ms
 *   per this requirement to avoid any ambiguity with "not yet due"
 *   vs. "wrapped almost all the way around").
 */

#ifndef TIMERCALL_TIME_H
#define TIMERCALL_TIME_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Compute elapsed time (in the same units as now/last, typically ms)
 * between `last` and `now`, correctly handling a single 32-bit
 * wraparound of the underlying counter.
 *
 * Uses unsigned subtraction, which is well-defined modulo 2^32 in C
 * and C++, so `now - last` is correct even when `now < last` due to
 * overflow of the free-running counter.
 */
static inline uint32_t timercall_elapsed(uint32_t now, uint32_t last)
{
    return (uint32_t)(now - last);
}

/**
 * Return true if `interval` time units have elapsed since `last`,
 * as measured against `now`, using wraparound-safe arithmetic.
 *
 * Valid for interval values up to 2^31-1 (per TIMERCALL-LLR-0007).
 */
static inline bool timercall_is_due(uint32_t now, uint32_t last, uint32_t interval)
{
    return timercall_elapsed(now, last) >= interval;
}

#ifdef __cplusplus
}
#endif

#endif /* TIMERCALL_TIME_H */
