# TIMERCALL-LLR-0007

## Requirement

> The software SHALL compute elapsed time between the last-fired timestamp
> and the current tick using unsigned wraparound-safe arithmetic, such that
> a task's due-check is correct even when the underlying millis()-style
> counter overflows from 0xFFFFFFFF back to 0x00000000, for any interval up
> to 2^31-1 ms.

## Background

A field report on a long-running ESP32S3Box unit (uptime > 49 days, i.e.
past a `millis()` 32-bit rollover) showed a scheduled task silently
stopping firing. The prior tick logic performed an inline
`nowMillis - lastExecMills` comparison directly in `TimerCall::loop()`,
which was never isolated into a reviewed, independently testable unit.

## Implementation

- `src/timercall_time.h` — pure, framework-independent (no `Arduino.h`,
  no HAL) header exposing:
  - `uint32_t timercall_elapsed(uint32_t now, uint32_t last)`
  - `bool timercall_is_due(uint32_t now, uint32_t last, uint32_t interval)`

  Both use unsigned subtraction, which is defined modulo 2^32 in C/C++,
  so the result is correct across a single wraparound of the counter.

- `src/TimerCall.cpp` — `TimerCall::loop()`, `TimerCall::forceOnce()`,
  and `TimerCall::forceRunStasticsOnce()` call `timercall_is_due()`
  instead of an inline `now - last >= interval`-style comparison.
  `TimerCall::runTask()` / `TimerCall::runStatTask()` store the new
  last-fired timestamp using the same `now` value that was used for the
  due-check, so production scheduling and the verified unit share one
  code path and one time base.

## Verification

- `test/native/test_timer_overflow.c` — host-native test (no framework
  dependency) that `#include`s `src/timercall_time.h` directly and
  asserts:
  - normal (non-overflow) elapsed/due-check behavior,
  - behavior exactly at, one tick before, and after the 32-bit rollover
    boundary (`0xFFFFFFFF` -> `0x00000000`),
  - correctness for interval values up to `2^31-1` ms spanning a
    wraparound.

  Run with:

  ```
  gcc -std=c11 -Wall -Wextra -Wno-unused-parameter \
      -o /tmp/test_timer_overflow test/native/test_timer_overflow.c
  /tmp/test_timer_overflow
  ```

  Expected: exit code `0`, output `ALL TESTS PASSED (TIMERCALL-LLR-0007)`.
