#include "simulated_sensor.h"

#include <stddef.h>

void simulated_sensor_init(
    simulated_sensor_t *sensor,
    float initial_temperature_c,
    float initial_relative_humidity_percent
)
{
    if (sensor == NULL) {
        return;
    }

    sensor->temperature_c = initial_temperature_c;
    sensor->relative_humidity_percent =
        initial_relative_humidity_percent;

    sensor->communication_available = true;
    sensor->temperature_valid = true;
    sensor->humidity_valid = true;
}

bool simulated_sensor_read_environment(
    void *context,
    thermostat_environment_sample_t *sample
)
{
    if (context == NULL || sample == NULL) {
        return false;
    }

    simulated_sensor_t *sensor = context;

    if (!sensor->communication_available) {
        sample->temperature_valid = false;
        sample->humidity_valid = false;
        return false;
    }

    sample->temperature_c = sensor->temperature_c;
    sample->relative_humidity_percent =
        sensor->relative_humidity_percent;

    sample->temperature_valid = sensor->temperature_valid;
    sample->humidity_valid = sensor->humidity_valid;

    return true;
}
