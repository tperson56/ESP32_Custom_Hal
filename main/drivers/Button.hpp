#pragma once

#include <atomic>
#include <cstdint>

#include "hal/Gpio.hpp"
#include "core/Event.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "esp_timer.h"
#include "esp_check.h"

#include "core/EventQueue.hpp"

static_assert(
    std::atomic<uint32_t>::is_always_lock_free,
    "Device generation must be lock-free"
);

class Button
{
public:
    using Callback = void (*)(void*);

    Button(gpio_num_t pin,
            EventQueue& queue,
            Callback callback,
            void* context = nullptr,
            uint32_t debounceMs = 30)
        : gpio_(pin, Gpio::Mode::Input, Gpio::Pull::Up),
          pin_(pin),
          queue_(queue),
          callback_(callback),
          context_(context),
          debounceUs_(static_cast<uint64_t>(debounceMs) * 1000)
    {
        esp_timer_create_args_t args = {};
        args.callback = &Button::debounceCallback;
        args.arg = &callbackContext_;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "button_debounce";

        ESP_ERROR_CHECK(
            esp_timer_create(&args, &debounceTimer_)
        );

        callbackContext_.queue = &queue_;
        callbackContext_.deviceId = id_;

        callbackContext_.generation.store(
            generation(),
            std::memory_order_relaxed
        );

        callbackContext_.enabled.store(
            true,
            std::memory_order_release
        );

        gpio_.attachInterrupt(
            GPIO_INTR_ANYEDGE,
            &Button::isrHandler,
            &callbackContext_
        );
    }

    Button(const Button&) = delete;
    Button& operator=(const Button&) = delete;

    ~Button()
    {
        stop();

        if(debounceTimer_ != nullptr)
        {
            ESP_ERROR_CHECK(
                esp_timer_delete(debounceTimer_)
            );

            debounceTimer_ = nullptr;
        }
    }

    void handleEvent(const Event& event)
    {
        if(!active_)
        {
            return;
        }

        if(event.sourceId != id_) { return; }

        if(event.generation != generation()) { return; }

        if (event.type == EventType::ButtonEdge)
        {
            // Stop the existing debounce timer.
            if (esp_timer_is_active(debounceTimer_))
            {
                ESP_ERROR_CHECK(
                    esp_timer_stop(debounceTimer_)
                );
            }

            // Record when this edge was processed.
            lastEdgeUs_ = esp_timer_get_time();
            debouncing_ = true;

            // Restart debounce timer
            ESP_ERROR_CHECK(
                esp_timer_start_once(
                    debounceTimer_,
                    debounceUs_
                )
            );

            return;
        }

        if (event.type == EventType::ButtonCheck)
        {
            if(!debouncing_)
            {
                return;
            }

            // Ignore stale timeout events.
            int64_t elapsed = esp_timer_get_time() - lastEdgeUs_;

            if (elapsed < static_cast<int64_t>(debounceUs_))
            {
                // Wait for the remaining debounce interval.
                if (!esp_timer_is_active(debounceTimer_))
                {
                    ESP_ERROR_CHECK(
                        esp_timer_start_once(
                            debounceTimer_,
                            debounceUs_ - elapsed
                        )
                    );
                }

                return;
            }

            bool pressed = !gpio_.read();

            if (pressed != wasPressed_)
            {
                wasPressed_ = pressed;

                if(pressed && callback_)
                {
                    callback_(context_);
                }
            }
            debouncing_ = false;
        }
    }

    void recover()
    {
        if(!active_) { return; }
        const bool pressed = !gpio_.read();

        // If a debounce is in progress, check whether
        // enough time has elapsed to accept the state.
        if(debouncing_)
        {
            const int64_t elapsed =
                esp_timer_get_time() - lastEdgeUs_;

            if(elapsed >= static_cast<int64_t>(debounceUs_))
            {
                if (pressed != wasPressed_)
                {
                    wasPressed_ = pressed;

                    if(pressed && callback_)
                    {
                        callback_(context_);
                    }
                }

                debouncing_ = false;
            }
            return;
        }

        // Detect a transition that might have been missed
        // because its interrupt event was dropped.
        if(pressed != wasPressed_)
        {
            lastEdgeUs_ = esp_timer_get_time();
            debouncing_ = true;
        
        if(esp_timer_is_active(debounceTimer_))
        {
            ESP_ERROR_CHECK(
                esp_timer_stop(debounceTimer_)
            );
        }

        ESP_ERROR_CHECK(
            esp_timer_start_once(
                debounceTimer_,
                debounceUs_
            )
        );
        }
    }

    void stop()
    {
        if(!active_) { return; }

        active_ = false;

        // Prevent callbacks from publishing new events.
        callbackContext_.enabled.store(
            false,
            std::memory_order_release
        );

        // Invalidate events belonging to this registration.
        const uint32_t nextGeneration =
            generation_.fetch_add(
                1,
                std::memory_order_relaxed
            ) + 1;
        
        callbackContext_.generation.store(
            nextGeneration,
            std::memory_order_relaxed
        );

        // Disable and remove the GPIO interrupt handler.
        gpio_.detachInterrupt();

        // Stop the debounce timer.
        if(debounceTimer_ != nullptr &&
            esp_timer_is_active(debounceTimer_))
        {
            ESP_ERROR_CHECK(
                esp_timer_stop(debounceTimer_)
            );
        }

        debouncing_ = false;
    }

    uint32_t id() const { return id_; }

    uint32_t generation() const
    {
        return generation_.load(
            std::memory_order_relaxed
        );
    }

private:
    static void isrHandler(void* arg)
    {
        auto* context = static_cast<CallbackContext*>(arg);

        if(!context->enabled.load(
            std::memory_order_acquire))
        {
            return;
        }

        Event event{
            EventType::ButtonEdge,
            context->deviceId,
            context->generation.load(
                std::memory_order_relaxed
            )
        };

        BaseType_t taskWoken = pdFALSE;

        context->queue->sendFromISR(event, &taskWoken);

        if (taskWoken == pdTRUE)
        {
            portYIELD_FROM_ISR();
        }
    }

    static void debounceCallback(void* arg)
    {
        auto* context = static_cast<CallbackContext*>(arg);

        if(!context->enabled.load(
            std::memory_order_acquire))
            {
                return;
            }
        
        Event event{
            EventType::ButtonCheck,
            context->deviceId,
            context->generation.load(
                std::memory_order_relaxed
            )
        };

        context->queue->send(event);
    }

    struct CallbackContext
    {
        EventQueue* queue = nullptr;
        uint32_t deviceId = 0;

        std::atomic<uint32_t> generation{1};
        std::atomic<bool> enabled{false};
    };

    Gpio gpio_;
    gpio_num_t pin_;

    EventQueue& queue_;

    Callback callback_;
    void* context_;

    esp_timer_handle_t debounceTimer_ = nullptr;

    uint64_t debounceUs_;

    bool debouncing_ = false;
    bool wasPressed_ = false;

    int64_t lastEdgeUs_ = 0;
    bool active_ = true;

    uint32_t id_ = 1;
    std::atomic<uint32_t> generation_{1};

    CallbackContext callbackContext_;
};