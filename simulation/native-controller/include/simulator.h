#ifndef SIMULATOR_H
#define SIMULATOR_H

#include "thermostat_controller.h"
#include "simulated_sensor.h"
#include "simulated_relay.h"

#include <stdbool.h>

#define SIMULATOR_MIN_TEMPERATURE_C (-40.0f)
#define SIMULATOR_MAX_TEMPERATURE_C (125.0f)
#define SIMULATOR_MAX_TICK_STEPS 1000U
#define SIMULATOR_DEFAULT_RATED_POWER_WATTS 1000.0f
#define SIMULATOR_DEFAULT_TARGET_TEMPERATURE_C 24.0f
#define SIMULATOR_MAX_RATED_POWER_WATTS 20000.0f

typedef struct {
    thermostat_controller_t controller;

    simulated_sensor_t sensor;
    simulated_relay_t relay;

    float rated_power_watts;
    float instantaneous_power_watts;
    double energy_consumed_kwh;
} simulator_t;

bool simulator_init(simulator_t *simulator);

/*
 * Initializes the simulator with a persisted thermostat target and mode.
 * The relay starts from its safe OFF state before the first control cycle.
 */
bool simulator_init_with_config(
    simulator_t *simulator,
    float target_temperature_c,
    thermostat_mode_t initial_mode
);

bool simulator_update(simulator_t *simulator);

bool simulator_set_temperature(
    simulator_t *simulator,
    float temperature_c
);

bool simulator_set_humidity(
    simulator_t *simulator,
    float relative_humidity_percent
);

bool simulator_set_measurement_validity(
    simulator_t *simulator,
    bool temperature_valid,
    bool humidity_valid
);

bool simulator_set_temperature_valid(
    simulator_t *simulator,
    bool temperature_valid
);

bool simulator_set_humidity_valid(
    simulator_t *simulator,
    bool humidity_valid
);

bool simulator_is_communication_available(
    const simulator_t *simulator
);

bool simulator_set_target_temperature(
    simulator_t *simulator,
    float target_temperature_c
);

bool simulator_set_rated_power(
    simulator_t *simulator,
    float rated_power_watts
);

bool simulator_advance_energy(
    simulator_t *simulator,
    double elapsed_seconds
);

bool simulator_restore_energy(
    simulator_t *simulator,
    double energy_kwh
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

bool simulator_set_relay_available(
    simulator_t *simulator,
    bool relay_available
);

bool simulator_rearm_actuator(simulator_t *simulator);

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

const thermostat_environment_sample_t *simulator_get_environment(
    const simulator_t *simulator
);

bool simulator_get_relay_state(
    const simulator_t *simulator
);

bool simulator_has_actuator_fault(
    const simulator_t *simulator
);

thermostat_controller_status_t simulator_get_controller_status(
    const simulator_t *simulator
);

#endif
