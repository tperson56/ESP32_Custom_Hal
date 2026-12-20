#pragma once

#include <cstdint>

#include "hal/Pwm.hpp"

class PwmLed
{
public:
    PwmLed(
        gpio_num_t pin,
        ledc_channel_t channel,
        ledc_timer_t timer,
        uint32_t frequencyHz = 5000,
        ledc_timer_bit_t resolution = LEDC_TIMER_10_BIT
    );

    ~PwmLed() = default;

    PwmLed(const PwmLed&) = delete;
    PwmLed& operator=(const PwmLed&) = delete;

    PwmLed(PwmLed&&) = delete;
    PwmLed& operator=(PwmLed&&) = delete;

    // Set brightness between 0 and 100 percent.
    void setBrightness(uint8_t percent);

    // Turn the LED off without disabling PWM.
    void off();

    // Advance to the next brightness level.
    void nextBrightness();

    // Return the current brightness percentage.
    uint8_t brightness() const;

    // Check whether the LED is illuminated.
    bool isOn() const;

private:
    Pwm pwm_;

    uint8_t brightness_ = 0;
    static constexpr uint8_t BrightnessLevels[5] = {0, 25, 50, 75, 100};
};