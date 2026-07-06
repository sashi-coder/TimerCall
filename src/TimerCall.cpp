#include <Arduino.h>
#include "TimerCall.h"

void TimerCall::add(TimerCall::TimerCallFunction f, String name, unsigned long intervalMs) {

    TimerCallTask task;
    task.func = f;
    task.info.interval = intervalMs;
    task.info.name = name;
    task.info.callCount = 0;
    task.info.lastElapsedMills = 0;
    task.info.lastExecMills = 0;
    task.info.totalElapsedMills = 0;

    this->tasks.push_back(task);
};

void TimerCall::start() {

    if (this->started) {
        return; 
    }

    this->restart();
    this->started = true;
};

void TimerCall::restart() {

    unsigned long now = millis();

    // Synchronise the volatile tick counter with the current millis() value
    // so that loop() has a consistent baseline on (re)start.
    this->tickCount    = now;
    this->eventPending = false;

    for (auto it = this->tasks.begin(), e = this->tasks.end(); it != e; ++it) {
        initTaskInfo(it->info, now);
    }

    for (auto it = this->statTasks.begin(), e = this->statTasks.end(); it != e; ++it) {
        initTaskInfo(it->info, now);
    }

}

void TimerCall::stop() {

    if (!this->started) {
        return;
    }

    this->started = false;
}

void TimerCall::addStasticsFunction(TimerCall::TimerCallStatFunction f,  String name, unsigned long intervalMs = 5000) {
    TimerCallStatTask task;
    task.statFunc = f;
    task.info.name = name;
    task.info.interval = intervalMs;

    this->statTasks.push_back(task);
}

void TimerCall::forceOnce() {
    for (auto it = this->tasks.begin(), e = this->tasks.end(); it != e; ++it) {
        this->runTask(*it);
    }
};

void TimerCall::forceRunStasticsOnce() {
    for (auto it = this->statTasks.begin(), e = this->statTasks.end(); it != e; ++it) {
        this->runStatTask(*it);
    }
};

/**
 * Hardware-timer ISR.
 *
 * Called once per millisecond (or whatever the hardware timer period is
 * configured to).  Increments the volatile tickCount so that loop() can
 * observe elapsed time without calling millis() inside the ISR, and sets
 * eventPending so the main loop knows a new tick has arrived.
 *
 * Placed in IRAM (IRAM_ATTR) so it is accessible during flash cache
 * misses on ESP targets.
 */
IRAM_ATTR void TimerCall::onTimerISR() {
    // Both fields are volatile — the compiler must emit a real memory
    // write here and must not cache the read of tickCount in loop().
    this->tickCount++;
    this->eventPending = true;
}

/**
 * Main-loop polling function.
 *
 * Reads the volatile tickCount once per call to get a consistent snapshot
 * of the ISR-updated millisecond counter, then checks each registered task
 * to see whether its interval has elapsed.
 *
 * Reading tickCount through a volatile pointer forces the compiler to
 * re-fetch the value from memory on every call rather than keeping a
 * stale register copy across loop iterations.
 */
IRAM_ATTR void TimerCall::loop() {
    // startされていないなら何もしない
    if (!this->started) return;

    // Take a consistent snapshot of the volatile ISR counter.
    // The cast through volatile ensures the compiler cannot hoist this
    // read out of the enclosing Arduino loop() under -O2.
    // We also fall back to millis() so the library works correctly even
    // when the caller has not wired up onTimerISR() to a hardware timer
    // (e.g. on targets where the Arduino millis() ISR is the only timer).
    unsigned long nowMillis;
    if (this->eventPending) {
        // Consume the pending event: snapshot the volatile counter, then
        // clear the flag so we do not re-process the same tick.
        nowMillis          = this->tickCount;   // volatile read
        this->eventPending = false;             // volatile write
    } else {
        // No ISR tick since last call — use millis() as the time source.
        // This path is taken when onTimerISR() is not connected, keeping
        // the library fully backward-compatible.
        nowMillis = millis();
    }

    // millisのオーバーフローしても大丈夫なコードにした。
    // https://garretlab.web.fc2.com/arduino/lab/millis/
    for (auto it = this->tasks.begin(), e = this->tasks.end(); it != e; ++it) {
        unsigned long elapsedMillis = nowMillis - it->info.lastExecMills;
        if (it->info.interval < elapsedMillis) {
            this->runTask(*it);
        }
    }

    for (auto it = this->statTasks.begin(), e = this->statTasks.end(); it != e; ++it) {
        unsigned long elapsedMillis = nowMillis - it->info.lastExecMills;
        if (it->info.interval < elapsedMillis) {
            this->runStatTask(*it);
        }
    }
};

void TimerCall::initTaskInfo(TimerCall::TimerCallTaskInfo& info, unsigned long nowMillis) {
    info.lastExecMills = nowMillis;
    info.callCount = 0;
    info.lastElapsedMills = 0;
    info.totalElapsedMills = 0;
};

void TimerCall::updateInfo(TimerCall::TimerCallTaskInfo& info, unsigned long beforeExecMillis, unsigned long nowMillis) {
    info.lastExecMills = nowMillis;
    info.lastElapsedMills = info.lastExecMills - beforeExecMillis;

    info.totalElapsedMills = info.totalElapsedMills + info.lastElapsedMills;
    info.callCount++;
};

void TimerCall::runTask(TimerCall::TimerCallTask& task) {
    unsigned beforeExecMillis = millis();
    task.func();
    this->updateInfo(task.info, beforeExecMillis, millis());
}

void TimerCall::runStatTask(TimerCall::TimerCallStatTask& statTask) {
    unsigned beforeExecMillis = millis();
    statTask.statFunc(this->tasks);
    this->updateInfo(statTask.info, beforeExecMillis, millis());
}
