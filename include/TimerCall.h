#pragma once

#include "Arduino.h"
#include <vector>

class TimerCall
{
    private:
        typedef void (*TimerCallFunction)();

    public:
        // Version of TimerCall. x.yz format.
        const double VERSION = 0.4;

        typedef struct {
            String name;
            unsigned long lastExecMills;
            unsigned long lastElapsedMills;   // 実行した時間（前回）
            unsigned long totalElapsedMills;  // 実行した時間（合計）
            unsigned long callCount;
            unsigned long interval;
        } TimerCallTaskInfo;

        typedef struct {
            TimerCall::TimerCallTaskInfo info;
            TimerCall::TimerCallFunction func;
        } TimerCallTask;

        typedef void (*TimerCallStatFunction)(std::vector<TimerCallTask> &tasks);

        typedef struct {
            TimerCall::TimerCallTaskInfo info;
            TimerCall::TimerCallStatFunction statFunc;
        } TimerCallStatTask;

        void add(TimerCall::TimerCallFunction f, String name, unsigned long interval);
        void addStasticsFunction(TimerCall::TimerCallStatFunction f, String name, unsigned long intervalinterval);
        
        // start timer (do nothing when timer is already started)
        void start();

        // restart timer (reset timer and start)
        void restart();

        // stop timer (no reset) 
        // Nothing happens when timer not started
        void stop();

        /** exec all tasks. (timer state not change) */
        void forceOnce();

        /** run AllStastics once */
        void forceRunStasticsOnce();

        /**
         * exec task when timer duration reached
         * call me at loop()
         */
        void loop();
        void dump();

        /**
         * Hardware-timer ISR entry point.
         * Must be called from the hardware timer ISR (or equivalent).
         * Increments tickCount so that loop() can detect elapsed time
         * without calling millis() inside the ISR.
         *
         * Declared IRAM_ATTR so it is placed in IRAM on ESP targets and
         * can be safely called from an interrupt context.
         */
        IRAM_ATTR void onTimerISR();

        /**
         * Millisecond tick counter incremented by onTimerISR().
         *
         * MUST be volatile: it is written in ISR context and read in
         * main-loop context.  Without volatile the compiler is free to
         * hoist the read out of the polling loop under -O2, causing
         * loop() to spin on a stale cached value and either miss a
         * scheduled interval or re-fire the same task repeatedly —
         * the same class of bug fixed in v0.3.0 ("All tasks ran every
         * tick(big bug!)").
         *
         * Declared public so that external ISR glue code (and the native
         * unit test that directly inspects the counter) can access it
         * without a friend declaration.
         */
        volatile unsigned long tickCount;

        /**
         * Set to true by onTimerISR() when tickCount has advanced.
         * Cleared by loop() after it has processed the new tick value.
         *
         * Also volatile for the same reason as tickCount: written in
         * ISR context, read in main-loop context.
         *
         * Declared public for the same reason as tickCount.
         */
        volatile bool eventPending;

    protected:
        unsigned long nowMills;
        std::vector<TimerCall::TimerCallTask> tasks;
        std::vector<TimerCall::TimerCallStatTask> statTasks;
        bool started = false;

        void initTaskInfo(TimerCall::TimerCallTaskInfo &info, unsigned long nowMillis);
        void updateInfo(TimerCall::TimerCallTaskInfo &info, unsigned long beforeExecMillis, unsigned long nowMillis);

    private:
        void runTask(TimerCall::TimerCallTask& task);
        void runStatTask(TimerCall::TimerCallStatTask& statTask);
};
