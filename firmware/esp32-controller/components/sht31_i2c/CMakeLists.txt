idf_component_register(
    SRCS "sht31_i2c.c"
    INCLUDE_DIRS "include"
    REQUIRES
        esp_driver_i2c
        esp_driver_gpio
        freertos
        sht31_protocol
)
