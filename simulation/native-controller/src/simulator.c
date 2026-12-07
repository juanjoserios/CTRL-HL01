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

    simulator->rated_power_watts =
        SIMULATOR_DEFAULT_RATED_POWER_WATTS;
    simulator->instantaneous_power_watts = 0.0f;
    simulator->energy_consumed_kwh = 0.0;

    return simulator_update(simulator);
}

bool simulator_update(simulator_t *simulator)
{
    if (simulator == NULL) {
        return false;
    }

    const bool updated = thermostat_step(
        &simulator->config,
        &simulator->controller_input,
        &simulator->controller_state,
        &simulator->controller_output
    );

    simulator->instantaneous_power_watts =
        updated &&
        simulator->controller_output.relay_on &&
        simulator->controller_output.fault == THERMOSTAT_FAULT_NONE
            ? simulator->rated_power_watts
            : 0.0f;

    return updated;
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

bool simulator_set_target_temperature(
    simulator_t *simulator,
    float target_temperature_c
)
{
    if (simulator == NULL || !isfinite(target_temperature_c)) {
        return false;
    }

    thermostat_config_t candidate = simulator->config;
    candidate.target_temperature_c = target_temperature_c;

    if (!thermostat_config_is_valid(&candidate)) {
        return false;
    }

    simulator->config = candidate;
    return simulator_update(simulator);
}

bool simulator_set_rated_power(
    simulator_t *simulator,
    float rated_power_watts
)
{
    if (simulator == NULL ||
        !isfinite(rated_power_watts) ||
        rated_power_watts <= 0.0f ||
        rated_power_watts > SIMULATOR_MAX_RATED_POWER_WATTS) {
        return false;
    }

    const float previous_power = simulator->rated_power_watts;
    simulator->rated_power_watts = rated_power_watts;

    if (!simulator_update(simulator)) {
        simulator->rated_power_watts = previous_power;
        (void)simulator_update(simulator);
        return false;
    }

    return true;
}

bool simulator_advance_energy(
    simulator_t *simulator,
    double elapsed_seconds
)
{
    if (simulator == NULL ||
        !isfinite(elapsed_seconds) ||
        elapsed_seconds <= 0.0) {
        return false;
    }

    if (!simulator_update(simulator)) {
        return false;
    }

    const double energy_increment =
        ((double)simulator->instantaneous_power_watts * elapsed_seconds)
        / 3600000.0;

    const double accumulated_energy =
        simulator->energy_consumed_kwh + energy_increment;

    if (!isfinite(accumulated_energy)) {
        return false;
    }

    simulator->energy_consumed_kwh = accumulated_energy;
    return true;
}

bool simulator_restore_energy(
    simulator_t *simulator,
    double energy_kwh
)
{
    if (simulator == NULL ||
        !isfinite(energy_kwh) ||
        energy_kwh < 0.0) {
        return false;
    }

    simulator->energy_consumed_kwh = energy_kwh;
    return true;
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
    if (simulator == NULL ||
        simulator->controller_input.mode != THERMOSTAT_MODE_MANUAL) {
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

    /*
     * A sensor fault cancels any pending manual ON request.
     * Recovery requires an explicit new manual command.
     */
    if (!sensor_valid) {
        simulator->controller_input.manual_relay_on = false;
    }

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
