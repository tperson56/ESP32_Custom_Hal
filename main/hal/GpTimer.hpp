#pragma once

#include <cstdint>
#include <atomic>

#include "driver/GpTimer.h"

class GpTimer
{
public:
    // Returns true if a higher-priority task was awakened.
    using Callback = bool (*)(void*);

    explicit GpTimer(
        uint32_t resolutionHz,
        Callback callback,
        void* context = nullptr
    );

    ~GpTimer();

    // Hardware timer ownership cannot be copied.
    GpTimer(const GpTimer&) = delete;
    GpTimer& operator=(const GpTimer&) = delete;

    // Moving is disabled to protect callback context.
    GpTimer(GpTimer&&) = delete;
    GpTimer& operator=(GpTimer&&) = delete;

    // Start periodic timer.
    void startPeriodic(uint64_t intervalUs);

    // Start one-shot timer.
    void startOnce(uint64_t delayUs);

    // Stop timer.
    void stop();

    // Returns true while an alarm is armed.
    // Does not necessarily indicate whether
    // the hardware counter is counting.
    bool isRunning() const;

private:
    // ESP-IDF interrupt callback adapter.
    static bool onAlarm(
        gptimer_handle_t timer,
        const gptimer_alarm_event_data_t* eventData,
        void* userContext
    );

    // Hardware timer handle.
    gptimer_handle_t handle_ = nullptr;

    // User callback.
    Callback callback_ = nullptr;

    // User-provided callback context.
    void* context_ = nullptr;

    // Timer resolution in Hz.
    uint32_t resolutionHz_ = 0;

    // True while a periodic or one-shot alarm is armed.
    std::atomic<bool> running_{false};

    // Tracks whether gptimer_start() succeeded.
    // Only the application task modifies this var.
    bool started_ = false;

    // True for a repeating alarm.
    bool periodic_ = false;
};