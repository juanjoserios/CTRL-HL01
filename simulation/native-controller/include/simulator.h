#ifndef SIMULATOR_H
#define SIMULATOR_H

#include "thermostat.h"

#include <stdbool.h>

#define SIMULATOR_MIN_TEMPERATURE_C (-40.0f)
#define SIMULATOR_MAX_TEMPERATURE_C (125.0f)
#define SIMULATOR_MAX_TICK_STEPS 1000U

typedef struct {
    thermostat_config_t config;
    thermostat_state_t controller_state;
    thermostat_input_t controller_input;
    thermostat_output_t controller_output;
} simulator_t;

bool simulator_init(simulator_t *simulator);

bool simulator_update(simulator_t *simulator);

bool simulator_set_temperature(
    simulator_t *simulator,
    float temperature_c
);

bool simulator_set_mode(
    simulator_t *simulator,
    thermostat_mode_t mode
);

bool simulator_set_manual_relay(
    simulator_t *simulator,
    bool relay_on
);

bool simulator_set_sensor_valid(
    simulator_t *simulator,
    bool sensor_valid
);

bool simulator_tick(
    simulator_t *simulator,
    unsigned int steps
);

const thermostat_config_t *simulator_get_config(
    const simulator_t *simulator
);

const thermostat_input_t *simulator_get_input(
    const simulator_t *simulator
);

const thermostat_output_t *simulator_get_output(
    const simulator_t *simulator
);

#endif
