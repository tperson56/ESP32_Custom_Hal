#include "hal/Pwm.hpp"

#include "esp_check.h"
#include "freertos/FreeRTOS.h"

Pwm::Pwm(
    gpio_num_t pin,
    ledc_channel_t channel,
    ledc_timer_t timer,
    uint32_t frequencyHz,
    ledc_timer_bit_t resolution)
    : pin_(pin),
      channel_(channel),
      timer_(timer),
      frequencyHz_(frequencyHz),
      resolution_(resolution)
{
    // Validate config
    configASSERT(frequencyHz_ > 0);
    const uint32_t bits =
        static_cast<uint32_t>(resolution_);
    configASSERT(bits >= 1 && bits <= 20);
    maxDuty_ = (1UL << bits) - 1UL;

    // Config the LEDC timer.
    ledc_timer_config_t timerConfig = {};

    timerConfig.speed_mode = SpeedMode;
    timerConfig.timer_num = timer_;
    timerConfig.duty_resolution = resolution_;
    timerConfig.freq_hz = frequencyHz_;
    timerConfig.clk_cfg = LEDC_AUTO_CLK;

    ESP_ERROR_CHECK(
        ledc_timer_config(&timerConfig)
    );

    // Config the LEDC output channel
    ledc_channel_config_t channelConfig = {};

    channelConfig.gpio_num = pin_;
    channelConfig.speed_mode = SpeedMode;
    channelConfig.channel = channel_;
    channelConfig.intr_type = LEDC_INTR_DISABLE;
    channelConfig.timer_sel = timer_;
    channelConfig.duty = 0;
    channelConfig.hpoint = 0;

    ESP_ERROR_CHECK(
        ledc_channel_config(&channelConfig)
    );
}

Pwm::~Pwm() { stop(); }

void Pwm::setDutyPercent(uint8_t percent)
{
    // Clamp percentage to 100%
    if(percent > 100) { percent = 100; }

    const uint32_t newDuty =
        static_cast<uint32_t>((static_cast<uint64_t>(maxDuty_) * percent) / 100ULL);

    setDuty(newDuty);
}

void Pwm::setDuty(uint32_t duty)
{
    // Prevent exceeding configured resolution
    if (duty > maxDuty_) { duty = maxDuty_; }

    ESP_ERROR_CHECK(
        ledc_set_duty(
            SpeedMode,
            channel_,
            duty
        )
    );

    ESP_ERROR_CHECK(
        ledc_update_duty(
            SpeedMode,
            channel_
        )
    );
    duty_ = duty;
}

uint32_t Pwm::duty() const { return duty_; }

uint32_t Pwm::maxDuty() const { return maxDuty_; }

void Pwm::stop()
{
    ESP_ERROR_CHECK(
        ledc_stop(
            SpeedMode,
            channel_,
            0
        )
    );

    duty_ = 0;
}
