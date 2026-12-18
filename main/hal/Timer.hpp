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
          void* context = nullptr)
    {
        esp_timer_create_args_t args = {};

        args.callback = callback;
        args.arg = context;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = name;

        ESP_ERROR_CHECK(
            esp_timer_create(&args, &handle_)
        );
    }

    // Prevent copying the underlying timer handle.
    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;

    ~Timer()
    {
        shutdown();
    }

    void startPeriodic(uint64_t intervalUs)
    {
        ESP_ERROR_CHECK(
            esp_timer_start_periodic(
                handle_,
                intervalUs
            )
        );
    }

    void startOnce(uint64_t delayUs)
    {
        ESP_ERROR_CHECK(
            esp_timer_start_once(
                handle_,
                delayUs
            )
        );
    }

    void stop()
    {
        if(esp_timer_is_active(handle_))
        {
            ESP_ERROR_CHECK(
                esp_timer_stop(handle_)
            );
        }
    }

    bool isRunning() const 
    {
        return esp_timer_is_active(handle_);
    }

    void shutdown()
    {
        if(handle_ == nullptr){ return; }

        stop();
        \
        ESP_ERROR_CHECK(
            esp_timer_delete(handle_)
        );

        handle_ = nullptr;
    }

private:
    esp_timer_handle_t handle_ = nullptr;
};