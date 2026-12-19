#include "hal/Gpio.hpp"

#include "esp_check.h"
#include "freertos/FreeRTOS.h"

Gpio::Gpio(gpio_num_t pin, Mode mode, Pull pull)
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

        ESP_ERROR_CHECK(gpio_config(&config));
}

Gpio::~Gpio()
{
    detachInterrupt();
}

void Gpio::write(bool state)
{
    if(mode_ == Mode::Output)
    {
        ESP_ERROR_CHECK(
            gpio_set_level(pin_, state ? 1 : 0)
        );
    }
}

bool Gpio::read() const{
    if(mode_ != Mode::Input) { return false; }

    return gpio_get_level(pin_) == 1;
}

void Gpio::high() { write(true); }

void Gpio::low() { write(false); }


void Gpio::attachInterrupt(
    gpio_int_type_t trigger,
    InterruptCallback callback,
    void* context)
{
    configASSERT(mode_ == Mode::Input);
    configASSERT(callback != nullptr);
    configASSERT(!interrupt_registered_);
    
    ESP_ERROR_CHECK(
        gpio_set_intr_type(pin_, trigger)
    );

    ESP_ERROR_CHECK(
        gpio_isr_handler_add(
            pin_,
            callback,
            context
        )
    );

    interrupt_registered_ = true;
}

void Gpio::detachInterrupt()
{
    if(!interrupt_registered_) { return; }

    ESP_ERROR_CHECK(
        gpio_intr_disable(pin_)
    );

    ESP_ERROR_CHECK(
        gpio_isr_handler_remove(pin_)
    );

    interrupt_registered_ = false;

    ESP_ERROR_CHECK(
        gpio_set_intr_type(
            pin_,
            GPIO_INTR_DISABLE
        )
    );
}