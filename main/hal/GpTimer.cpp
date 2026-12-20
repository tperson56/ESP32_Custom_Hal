#include "hal/GpTimer.hpp"

#include <limits>

#include "esp_check.h"
#include "freertos/FreeRTOS.h"

namespace
{
    uint64_t microsecondsToTicks(
        uint64_t microseconds,
        uint32_t resolutionHz)
    {
        configASSERT(microseconds > 0);
        configASSERT(resolutionHz > 0);

        constexpr uint64_t Scale = 1000000ULL;

        const uint64_t seconds = microseconds / Scale;
        const uint64_t remainder = microseconds % Scale;

        const uint64_t maxValue =
            std::numeric_limits<uint64_t>::max();
        
        configASSERT(
            seconds <= maxValue / resolutionHz
        );

        const uint64_t wholeTicks =
            seconds * resolutionHz;

        const uint64_t fractionalTicks =
            (remainder * resolutionHz + Scale - 1) / Scale;

        configASSERT(
            wholeTicks <= maxValue - fractionalTicks
        );

        const uint64_t ticks =
            wholeTicks + fractionalTicks;

        configASSERT(ticks > 0);

        return ticks;
    }
}

GpTimer::GpTimer(
    uint32_t resolutionHz,
    Callback callback,
    void* context)
    : callback_(callback),
      context_(context),
      resolutionHz_(resolutionHz)
{
    configASSERT(resolutionHz_ > 0);
    configASSERT(callback_ != nullptr);

    gptimer_config_t config = {};

    config.clk_src = GPTIMER_CLK_SRC_DEFAULT;
    config.direction = GPTIMER_COUNT_UP;
    config.resolution_hz = resolutionHz_;

    ESP_ERROR_CHECK(
        gptimer_new_timer(&config, &handle_)
    );

    gptimer_event_callbacks_t callbacks = {};

    callbacks.on_alarm = &GpTimer::onAlarm;

    ESP_ERROR_CHECK(
        gptimer_register_event_callbacks(
            handle_,
            &callbacks,
            this
        )
    );

    ESP_ERROR_CHECK(
        gptimer_enable(handle_)
    );
}

GpTimer::~GpTimer()
{
    stop();

    if(handle_ != nullptr)
    {
        ESP_ERROR_CHECK(
            gptimer_disable(handle_)
        );

        ESP_ERROR_CHECK(
            gptimer_del_timer(handle_)
        );

        handle_ = nullptr;
    }
}

void GpTimer::startPeriodic(uint64_t intervalUs)
{
    stop();

    const uint64_t ticks =
        microsecondsToTicks(
            intervalUs,
            resolutionHz_
        );
    periodic_ = true;

    gptimer_alarm_config_t alarm = {};

    alarm.alarm_count = ticks;
    alarm.reload_count = 0;
    alarm.flags.auto_reload_on_alarm = true;

    ESP_ERROR_CHECK(
        gptimer_set_raw_count(handle_, 0)
    );

    ESP_ERROR_CHECK(
        gptimer_set_alarm_action(
            handle_,
            &alarm
        )
    );

    running_.store(
        true,
        std::memory_order_release
    );

    ESP_ERROR_CHECK(
        gptimer_start(handle_)
    );

    started_ = true;
}

void GpTimer::startOnce(uint64_t delayUs)
{
    stop();

    const uint64_t ticks =
        microsecondsToTicks(
            delayUs,
            resolutionHz_
        );
    
    periodic_ = false;

    gptimer_alarm_config_t alarm = {};

    alarm.alarm_count = ticks;
    alarm.reload_count = 0;
    alarm.flags.auto_reload_on_alarm = false;

    ESP_ERROR_CHECK(
        gptimer_set_raw_count(handle_, 0)
    );

    ESP_ERROR_CHECK(
        gptimer_set_alarm_action(
            handle_,
            &alarm
        )
    );

    running_.store(
        true,
        std::memory_order_release
    );

    ESP_ERROR_CHECK(
        gptimer_start(handle_)
    );

    started_ = true;
}

void GpTimer::stop()
{
    // Prevent the callback from publishing
    // additional application events.
    running_.store(
        false,
        std::memory_order_release
    );

    if(!started_) { return; }

    ESP_ERROR_CHECK(
        gptimer_stop(handle_)
    );

    started_ = false;
}

bool GpTimer::isRunning() const
{
    return running_.load(
        std::memory_order_acquire
    );
}

bool GpTimer::onAlarm(
    gptimer_handle_t timer,
    const gptimer_alarm_event_data_t* eventData,
    void* userContext)
{
    (void)timer;
    (void)eventData;

    auto* instance = static_cast<GpTimer*>(userContext);
    if(instance == nullptr){ return false; }

    if(!instance->running_.load(
        std::memory_order_acquire))
    { return false; }

    if(!instance->periodic_)
    {
        instance->running_.store(
            false,
            std::memory_order_release
        );
    }

    if(instance->callback_ != nullptr)
    {
        return instance->callback_(
            instance->context_
        );
    }

    return false;
}