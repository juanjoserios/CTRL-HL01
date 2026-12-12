idf_component_register(
    SRCS "app_main.c"
    INCLUDE_DIRS "."
    REQUIRES
        esp_driver_gpio
        freertos
        lcd1602
        button_manager
        relay_manager
)
