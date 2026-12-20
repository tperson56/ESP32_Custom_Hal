idf_component_register(
    SRCS "main.cpp"
         "hal/Gpio.cpp"
         "hal/Timer.cpp"
         "hal/GpTimer.cpp"
         "hal/Pwm.cpp"
         "hal/Uart.cpp"
         "drivers/Led.cpp"
         "drivers/Button.cpp"
         "drivers/PwmLed.cpp"
         

    INCLUDE_DIRS "."

    PRIV_REQUIRES
        esp_driver_gpio
        esp_driver_gptimer
        esp_driver_ledc
        esp_driver_uart
        esp_timer
    )
