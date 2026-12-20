#pragma once

#include <cstdint>

#include "driver/gpio.h"
#include "driver/ledc.h"

class Pwm
{
public:
    Pwm(
        gpio_num_t pin,
        ledc_channel_t channel,
        ledc_timer_t timer,
        uint32_t frequencyHz = 5000,
        ledc_timer_bit_t resolution = LEDC_TIMER_10_BIT
    );

    ~Pwm();

    Pwm(const Pwm&) = delete;
    Pwm& operator=(const Pwm&) = delete;

    Pwm(Pwm&&) = delete;
    Pwm& operator=(Pwm&&) = delete;

    // Set duty cycle as a percentage (0-100)
    void setDutyPercent(uint8_t percent);

    // Set raw duty value
    void setDuty(uint32_t duty);

    // Return the last requested duty value.
    uint32_t duty() const;

    // Return the max duty value
    uint32_t maxDuty() const;

    // Set output to zero duty
    void stop();

private:
    gpio_num_t pin_;

    ledc_channel_t channel_;
    ledc_timer_t timer_;

    uint32_t frequencyHz_;
    ledc_timer_bit_t resolution_;

    uint32_t maxDuty_ = 0;
    uint32_t duty_ = 0;

    static constexpr ledc_mode_t SpeedMode = LEDC_LOW_SPEED_MODE;
};