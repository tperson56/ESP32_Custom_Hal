idf_component_register(
    SRCS "main.cpp"
         "hal/Gpio.cpp"
         "hal/Timer.cpp"
         "hal/GpTimer.cpp"
         "drivers/Led.cpp"
         "drivers/Button.cpp"
         

    INCLUDE_DIRS "."

    PRIV_REQUIRES
        esp_driver_gpio
        esp_driver_gptimer
        esp_timer
    )
