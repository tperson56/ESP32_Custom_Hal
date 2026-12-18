#pragma once

#include <cstdint>

#include "esp_timer.h"
#include "esp_check.h"

class Timer
{
public:
    using Callback = void (*)(void*);

    Timer(const char* name,
          Callback callback,
          void* context = nullptr);
    
    ~Timer();

    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;

    Timer(Timer&&) = delete;
    Timer& operator=(Timer&&) = delete;

    void startPeriodic(uint64_t intervalUs);
    void startOnce(uint64_t delayUs);

    void stop();
    void shutdown();

    bool isRunning() const;

private:
    esp_timer_handle_t handle_ = nullptr;
};