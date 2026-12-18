#pragma once

#include "hal/Gpio.hpp"

class Led
{
public:
    explicit Led(gpio_num_t pin)
        : gpio_(pin, Gpio::Mode::Output)
    {
        off();
    }

    void on()
    {
        state_ = true;
        gpio_.write(state_);
    }

    void off()
    {
        state_ = false;
        gpio_.write(state_);
    }

    void toggle()
    {
        state_ = !state_;
        gpio_.write(state_);
    }

    bool isOn() const
    {
        return state_;
    }

private:
    Gpio gpio_;
    bool state_ = false;
};