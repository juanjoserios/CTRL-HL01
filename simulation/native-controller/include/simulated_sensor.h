#ifndef SIMULATED_SENSOR_H
#define SIMULATED_SENSOR_H

#include "thermostat_io.h"

#include <stdbool.h>

typedef struct {
    float temperature_c;
    float relative_humidity_percent;

    bool communication_available;
    bool temperature_valid;
    bool humidity_valid;
} simulated_sensor_t;

void simulated_sensor_init(
    simulated_sensor_t *sensor,
    float initial_temperature_c,
    float initial_relative_humidity_percent
);

bool simulated_sensor_read_environment(
    void *context,
    thermostat_environment_sample_t *sample
);

#endif
