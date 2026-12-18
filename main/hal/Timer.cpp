#include "hal/Timer.hpp"

#include "esp_check.h"

Timer::Timer(
    const char* name,
    Callback callback,
    void* context)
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

Timer::~Timer()
{
    shutdown();
}

void Timer::startPeriodic(uint64_t intervalUs)
{
    ESP_ERROR_CHECK(
        esp_timer_start_periodic(
            handle_,
            intervalUs
        )
    );
}

void Timer::startOnce(uint64_t delayUs)
{
    ESP_ERROR_CHECK(
        esp_timer_start_once(
            handle_,
            delayUs
        )
    );
}

void Timer::stop()
{
    if(handle_ != nullptr &&
        esp_timer_is_active(handle_))
        {
            ESP_ERROR_CHECK(
                esp_timer_stop(handle_)
            );
        }
}

void Timer::shutdown()
{
    if(handle_ == nullptr) { return; }

    stop();

    ESP_ERROR_CHECK(
        esp_timer_delete(handle_)
    );

    handle_ = nullptr;
}

bool Timer::isRunning() const{
    return handle_ != nullptr && esp_timer_is_active(handle_);
}