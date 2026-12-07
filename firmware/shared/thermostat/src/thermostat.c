#include "thermostat.h"

#include <math.h>
#include <stddef.h>

#define THERMOSTAT_MIN_TEMPERATURE_C (-40.0f)
#define THERMOSTAT_MAX_TEMPERATURE_C (125.0f)
#define THERMOSTAT_MAX_DIFFERENTIAL_C (10.0f)

void thermostat_init(thermostat_state_t *state)
{
    if (state == NULL) {
        return;
    }

    state->relay_on = false;
    state->manual_rearm_required = false;
}

bool thermostat_config_is_valid(
    const thermostat_config_t *config
)
{
    if (config == NULL) {
        return false;
    }

    if (!isfinite(config->target_temperature_c) ||
        !isfinite(config->differential_c)) {
        return false;
    }

    if (config->target_temperature_c < THERMOSTAT_MIN_TEMPERATURE_C ||
        config->target_temperature_c > THERMOSTAT_MAX_TEMPERATURE_C) {
        return false;
    }

    if (config->differential_c <= 0.0f ||
        config->differential_c > THERMOSTAT_MAX_DIFFERENTIAL_C) {
        return false;
    }

    const float lower_threshold =
        config->target_temperature_c - config->differential_c;

    const float upper_threshold =
        config->target_temperature_c + config->differential_c;

    if (lower_threshold < THERMOSTAT_MIN_TEMPERATURE_C ||
        upper_threshold > THERMOSTAT_MAX_TEMPERATURE_C) {
        return false;
    }

    return true;
}

bool thermostat_step(
    const thermostat_config_t *config,
    const thermostat_input_t *input,
    thermostat_state_t *state,
    thermostat_output_t *output
)
{
    if (output == NULL) {
        return false;
    }

    output->relay_on = false;
    output->fault = THERMOSTAT_FAULT_CONFIG_INVALID;

    if (config == NULL || input == NULL || state == NULL) {
        if (state != NULL) {
            state->relay_on = false;
        }
        return false;
    }

    if (!thermostat_config_is_valid(config)) {
        state->relay_on = false;
        return false;
    }

    if (input->mode != THERMOSTAT_MODE_AUTO &&
        input->mode != THERMOSTAT_MODE_MANUAL) {
        state->relay_on = false;
        output->fault = THERMOSTAT_FAULT_MODE_INVALID;
        return false;
    }

    if (!input->sensor_valid ||
        !isfinite(input->temperature_c) ||
        input->temperature_c < THERMOSTAT_MIN_TEMPERATURE_C ||
        input->temperature_c > THERMOSTAT_MAX_TEMPERATURE_C) {
        state->relay_on = false;
        state->manual_rearm_required = true;
        output->fault = THERMOSTAT_FAULT_SENSOR_INVALID;
        return true;
    }

    if (input->mode == THERMOSTAT_MODE_MANUAL) {
        if (state->manual_rearm_required) {
            if (!input->manual_relay_on) {
                state->manual_rearm_required = false;
            }

            state->relay_on = false;
        } else {
            state->relay_on = input->manual_relay_on;
        }
    } else {
        const float upper_threshold =
            config->target_temperature_c + config->differential_c;

        const float lower_threshold =
            config->target_temperature_c - config->differential_c;

        if (input->temperature_c >= upper_threshold) {
            state->relay_on = true;
        } else if (input->temperature_c <= lower_threshold) {
            state->relay_on = false;
        }
        /* Inside the hysteresis band, preserve the previous state. */
    }

    output->relay_on = state->relay_on;
    output->fault = THERMOSTAT_FAULT_NONE;

    return true;
}
