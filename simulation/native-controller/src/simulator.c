#include "simulator.h"

#include <math.h>
#include <stddef.h>

#define SIMULATOR_DEFAULT_TARGET_C 24.0f
#define SIMULATOR_DEFAULT_DIFFERENTIAL_C 1.0f
#define SIMULATOR_DEFAULT_TEMPERATURE_C 22.0f

#define SIMULATOR_COOLING_STEP_C 0.35f
#define SIMULATOR_HEATING_STEP_C 0.15f

bool simulator_init(simulator_t *simulator)
{
    if (simulator == NULL) {
        return false;
    }

    simulator->config.target_temperature_c =
        SIMULATOR_DEFAULT_TARGET_C;

    simulator->config.differential_c =
        SIMULATOR_DEFAULT_DIFFERENTIAL_C;

    simulator->controller_input.mode = THERMOSTAT_MODE_AUTO;
    simulator->controller_input.manual_relay_on = false;
    simulator->controller_input.sensor_valid = true;
    simulator->controller_input.temperature_c =
        SIMULATOR_DEFAULT_TEMPERATURE_C;

    thermostat_init(&simulator->controller_state);

    simulator->controller_output.relay_on = false;
    simulator->controller_output.fault = THERMOSTAT_FAULT_NONE;

    return simulator_update(simulator);
}

bool simulator_update(simulator_t *simulator)
{
    if (simulator == NULL) {
        return false;
    }

    return thermostat_step(
        &simulator->config,
        &simulator->controller_input,
        &simulator->controller_state,
        &simulator->controller_output
    );
}

bool simulator_set_temperature(
    simulator_t *simulator,
    float temperature_c
)
{
    if (simulator == NULL ||
        !isfinite(temperature_c) ||
        temperature_c < SIMULATOR_MIN_TEMPERATURE_C ||
        temperature_c > SIMULATOR_MAX_TEMPERATURE_C) {
        return false;
    }

    simulator->controller_input.temperature_c = temperature_c;
    return simulator_update(simulator);
}

bool simulator_set_mode(
    simulator_t *simulator,
    thermostat_mode_t mode
)
{
    if (simulator == NULL ||
        (mode != THERMOSTAT_MODE_AUTO &&
         mode != THERMOSTAT_MODE_MANUAL)) {
        return false;
    }

    simulator->controller_input.mode = mode;
    return simulator_update(simulator);
}

bool simulator_set_manual_relay(
    simulator_t *simulator,
    bool relay_on
)
{
    if (simulator == NULL) {
        return false;
    }

    simulator->controller_input.manual_relay_on = relay_on;
    return simulator_update(simulator);
}

bool simulator_set_sensor_valid(
    simulator_t *simulator,
    bool sensor_valid
)
{
    if (simulator == NULL) {
        return false;
    }

    simulator->controller_input.sensor_valid = sensor_valid;
    return simulator_update(simulator);
}

bool simulator_tick(
    simulator_t *simulator,
    unsigned int steps
)
{
    if (simulator == NULL ||
        steps == 0U ||
        steps > SIMULATOR_MAX_TICK_STEPS) {
        return false;
    }

    for (unsigned int i = 0; i < steps; i++) {
        if (!simulator_update(simulator)) {
            return false;
        }

        if (simulator->controller_output.relay_on) {
            simulator->controller_input.temperature_c -=
                SIMULATOR_COOLING_STEP_C;
        } else {
            simulator->controller_input.temperature_c +=
                SIMULATOR_HEATING_STEP_C;
        }

        if (simulator->controller_input.temperature_c <
            SIMULATOR_MIN_TEMPERATURE_C) {
            simulator->controller_input.temperature_c =
                SIMULATOR_MIN_TEMPERATURE_C;
        }

        if (simulator->controller_input.temperature_c >
            SIMULATOR_MAX_TEMPERATURE_C) {
            simulator->controller_input.temperature_c =
                SIMULATOR_MAX_TEMPERATURE_C;
        }
    }

    return simulator_update(simulator);
}

const thermostat_config_t *simulator_get_config(
    const simulator_t *simulator
)
{
    return simulator == NULL ? NULL : &simulator->config;
}

const thermostat_input_t *simulator_get_input(
    const simulator_t *simulator
)
{
    return simulator == NULL ? NULL : &simulator->controller_input;
}

const thermostat_output_t *simulator_get_output(
    const simulator_t *simulator
)
{
    return simulator == NULL ? NULL : &simulator->controller_output;
}
