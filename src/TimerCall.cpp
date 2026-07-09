#include <Arduino.h>
#include "TimerCall.h"
#include "timercall_time.h"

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
    unsigned long nowMillis = millis();
    for (auto it = this->tasks.begin(), e = this->tasks.end(); it != e; ++it) {
        this->runTask(*it, nowMillis);
    }
};

void TimerCall::forceRunStasticsOnce() {
    unsigned long nowMillis = millis();
    for (auto it = this->statTasks.begin(), e = this->statTasks.end(); it != e; ++it) {
        this->runStatTask(*it, nowMillis);
    }
};

IRAM_ATTR void TimerCall::loop() {
    // startされていないなら何もしない
    if (!this->started) return;

    // Wraparound-safe scheduling math (TIMERCALL-LLR-0007): the due-check
    // is delegated to timercall_is_due(), which uses unsigned subtraction
    // so it stays correct across a millis() rollover from 0xFFFFFFFF to
    // 0x00000000. See src/timercall_time.h and
    // test/native/test_timer_overflow.c for the verified implementation.
    unsigned long nowMillis = millis();

    for (auto it = this->tasks.begin(), e = this->tasks.end(); it != e; ++it) {
        if (timercall_is_due((uint32_t)nowMillis, (uint32_t)it->info.lastExecMills, (uint32_t)it->info.interval)) {
            this->runTask(*it, nowMillis);
        }
    }

    for (auto it = this->statTasks.begin(), e = this->statTasks.end(); it != e; ++it) {
        if (timercall_is_due((uint32_t)nowMillis, (uint32_t)it->info.lastExecMills, (uint32_t)it->info.interval)) {
            this->runStatTask(*it, nowMillis);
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

void TimerCall::runTask(TimerCall::TimerCallTask& task, unsigned long now) {
    unsigned long beforeExecMillis = millis();
    task.func();
    this->updateInfo(task.info, beforeExecMillis, millis());

    // Store the last-fired timestamp using the same `now` value that was
    // used by loop()/forceOnce() to decide this task was due, so the next
    // due-check and this stored timestamp share one consistent time base
    // (TIMERCALL-LLR-0007), rather than drifting by the callback's own
    // execution time.
    task.info.lastExecMills = now;
}

void TimerCall::runStatTask(TimerCall::TimerCallStatTask& statTask, unsigned long now) {
    unsigned long beforeExecMillis = millis();
    statTask.statFunc(this->tasks);
    this->updateInfo(statTask.info, beforeExecMillis, millis());

    // See runTask(): keep the last-fired timestamp aligned with the `now`
    // used for the due-check (TIMERCALL-LLR-0007).
    statTask.info.lastExecMills = now;
}