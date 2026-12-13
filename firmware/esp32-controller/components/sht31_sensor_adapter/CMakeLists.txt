idf_component_register(
    SRCS "sht31_sensor_adapter.c"
    INCLUDE_DIRS "include"
    REQUIRES
        sht31_i2c
        controller
)
