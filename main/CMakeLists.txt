idf_component_register(
    SRCS "main.cpp"
         "hal/Gpio.cpp"
         "hal/Timer.cpp"
         "drivers/Led.cpp"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        esp_driver_gpio
        esp_timer
    )
