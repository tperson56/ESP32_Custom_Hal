#include "drivers/PwmLed.hpp"

PwmLed::PwmLed(
    gpio_num_t pin,
    ledc_channel_t channel,
    ledc_timer_t timer,
    uint32_t frequencyHz,
    ledc_timer_bit_t resolution)
    : pwm_(
        pin,
        channel,
        timer,
        frequencyHz,
        resolution
    )
{ 
    off();
}

void PwmLed::setBrightness(uint8_t percent)
{
    if(percent > 100) { percent = 100; }
    pwm_.setDutyPercent(percent);
    brightness_ = percent;
}

void PwmLed::off()
{
    setBrightness(0);
}

void PwmLed::nextBrightness()
{
    //Cycle through brightnesses
    if(brightness_ < 25) { setBrightness(25); } 
    else if(brightness_ < 50) { setBrightness(50); }
    else if(brightness_ < 75) { setBrightness(75); }
    else if(brightness_ < 100) { setBrightness(100); }
    else { setBrightness(0); }
}

uint8_t PwmLed::brightness() const
{
    return brightness_;
}

bool PwmLed::isOn() const{
    return brightness_ > 0;
}