
#include "drivers/Led.hpp"


    Led::Led(gpio_num_t pin)
        : gpio_(pin, Gpio::Mode::Output)
    {
        off();
    }

    void Led::on()
    {
        state_ = true;
        gpio_.write(state_);
    }

    void Led::off()
    {
        state_ = false;
        gpio_.write(state_);
    }

    void Led::toggle()
    {
        state_ = !state_;
        gpio_.write(state_);
    }

    bool Led::isOn() const
    {
        return state_;
    }
