idf_component_register(
    SRCS "app_main.c"
    INCLUDE_DIRS "."
    REQUIRES
        freertos
        lcd1602
        button_manager
        relay_manager
        led_manager
        sensor_status_ui
        controller
        sht31_sensor_adapter
)
