#pragma once

#include "hal/Gpio.hpp"
#include "core/Event.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "esp_timer.h"
#include "esp_check.h"

class Button
{
public:
    using Callback = void (*)(void*);

    Button(gpio_num_t pin,
            QueueHandle_t queue,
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
        args.arg = this;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "button_debounce";

        ESP_ERROR_CHECK(
            esp_timer_create(&args, &debounceTimer_)
        );

        ESP_ERROR_CHECK(
            gpio_set_intr_type(pin_, GPIO_INTR_ANYEDGE)
        );

        ESP_ERROR_CHECK(
            gpio_isr_handler_add(
                pin_,
                &Button::isrHandler,
                this
            )
        );
    }

    Button(const Button&) = delete;
    Button& operator=(const Button&) = delete;

    ~Button()
    {
        ESP_ERROR_CHECK(gpio_isr_handler_remove(pin_));

        if(esp_timer_is_active(debounceTimer_))
        {
            ESP_ERROR_CHECK(esp_timer_stop(debounceTimer_));
        }

        ESP_ERROR_CHECK(esp_timer_delete(debounceTimer_));
    }

    void handleEvent(EventType type)
    {
        if (type == EventType::ButtonEdge)
        {
            if(!debouncing_)
            {
                debouncing_ = true;

                ESP_ERROR_CHECK(
                    esp_timer_start_once(
                        debounceTimer_,
                        debounceUs_
                    )
                );
            }

            return;
        }

        if (type == EventType::ButtonCheck)
        {
            // With pull-up enabled, LOW means pressed.
            bool pressed = !gpio_.read();

            if (pressed && !wasPressed_)
            {
                wasPressed_ = true;

                if (callback_)
                {
                    callback_(context_);
                }
            }
            else if (!pressed)
            {
                wasPressed_ = false;
            }

            debouncing_ = false;
        }
    }
private:
    static void isrHandler(void* arg)
    {
        auto* button = static_cast<Button*>(arg);

        Event event{
            EventType::ButtonEdge,
            button
        };

        BaseType_t taskWoken = pdFALSE;

        xQueueSendFromISR(
            button->queue_,
            &event,
            &taskWoken
        );

        if (taskWoken == pdTRUE)
        {
            portYIELD_FROM_ISR();
        }
    }

    static void debounceCallback(void* arg)
    {
        auto* button = static_cast<Button*>(arg);
        
        Event event{
            EventType::ButtonCheck,
            button
        };

        xQueueSend(
            button->queue_,
            &event,
            0
        );
    }

    Gpio gpio_;
    gpio_num_t pin_;

    QueueHandle_t queue_;

    Callback callback_;
    void* context_;

    esp_timer_handle_t debounceTimer_ = nullptr;

    uint64_t debounceUs_;

    bool debouncing_ = false;
    bool wasPressed_ = false;
};