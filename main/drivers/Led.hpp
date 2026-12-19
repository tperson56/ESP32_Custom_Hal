#pragma once

#include "hal/Gpio.hpp"

class Led
{
public:
    explicit Led(gpio_num_t pin);

    void on();
    void off();
    void toggle();

    bool isOn() const;

private:
    Gpio gpio_;
    bool state_ = false;
};