#pragma once

#include "driver/gpio.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

class Gpio
{
public:

    enum class Mode
    {
        Input,
        Output
    };

    enum class Pull
    {
        None,
        Up,
        Down
    };
    Gpio(gpio_num_t pin,
            Mode mode = Mode::Output,
            Pull pull = Pull::None)
            : pin_(pin),
              mode_(mode)
    {
        gpio_config_t config = {};

        config.pin_bit_mask = 1ULL << pin_;

        config.mode = 
            mode == Mode::Output ? GPIO_MODE_OUTPUT : GPIO_MODE_INPUT;

        config.pull_up_en = 
            pull == Pull::Up ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;

        config.pull_down_en =
            pull == Pull::Down ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE;

        config.intr_type = GPIO_INTR_DISABLE;

        ESP_ERROR_CHECK(gpio_config(&config));
    
    }
    
    // Prevent two objects from owning the same GPIO handler.
    Gpio(const Gpio&) = delete;
    Gpio& operator=(const Gpio&) = delete;

    ~Gpio()
    {
        if (interrupt_registered_)
        {
            ESP_ERROR_CHECK(gpio_isr_handler_remove(pin_));
        }
    }

        void write(bool state)
        {
            if (mode_ == Mode::Output)
            {
                ESP_ERROR_CHECK(gpio_set_level(pin_, state ? 1 : 0));
            }
        }

        bool read() const
        {
            if(mode_ != Mode::Input)
            {
                return false;
            }

            return gpio_get_level(pin_) == 1;
        }

        void high()
        {
            write(true);
        }

        void low()
        {
            write(false);
        }

        // Requires gpio_install_isr_service() first.
        void enableFallingInterrupt(TaskHandle_t task)
        {
            ESP_ERROR_CHECK(gpio_set_intr_type(
                pin_, GPIO_INTR_NEGEDGE
            ));

            task_ = task;

            ESP_ERROR_CHECK(gpio_isr_handler_add(
                pin_, &Gpio::isrHandler, this
            ));

            interrupt_registered_ = true;
        }
    private:
        static void isrHandler(void* arg)
        {
            auto* gpio = static_cast<Gpio*>(arg);

            BaseType_t task_woken = pdFALSE;

            vTaskNotifyGiveFromISR(
                gpio->task_,
                &task_woken
            );

            if (task_woken == pdTRUE)
            {
                portYIELD_FROM_ISR();
            }
        }
        gpio_num_t pin_;
        Mode mode_;

        TaskHandle_t task_ = nullptr;
        bool interrupt_registered_ = false;
};