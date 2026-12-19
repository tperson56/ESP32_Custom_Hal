#pragma once

#include "driver/gpio.h"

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

    using InterruptCallback = void (*)(void*);

    Gpio(gpio_num_t pin,
            Mode mode = Mode::Output,
            Pull pull = Pull::None);

    // Prevent two objects from owning the same GPIO handler.
    Gpio(const Gpio&) = delete;
    Gpio& operator=(const Gpio&) = delete;

    ~Gpio();

    void write(bool state);
    bool read() const;

    void high();
    void low();

    void attachInterrupt(
        gpio_int_type_t trigger,
        InterruptCallback callback,
        void* context);

        void detachInterrupt();

private:
    gpio_num_t pin_;
    Mode mode_;

    bool interrupt_registered_ = false;
};