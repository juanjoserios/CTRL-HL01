#include "thermostat_controller.h"

#include <math.h>
#include <stddef.h>

static bool is_valid_mode(thermostat_mode_t mode)
{
    return mode == THERMOSTAT_MODE_AUTO ||
           mode == THERMOSTAT_MODE_MANUAL;
}

static bool controller_is_ready(
    thermostat_controller_t *controller
)
{
    if (controller == NULL) {
        return false;
    }

    if (!controller->initialized) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_NOT_INITIALIZED;
        return false;
    }

    if (controller->actuator_fault_latched) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_ACTUATOR_FAULT_LATCHED;
        return false;
    }

    return true;
}

static bool force_safe_output(
    thermostat_controller_t *controller
)
{
    if (!controller->relay.write_relay(
            controller->relay.context,
            false
        )) {
        controller->actuator_fault_latched = true;
        controller->output.relay_on = false;
        controller->core_state.relay_on = false;
        controller->input.manual_relay_on = false;
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_SAFE_STATE_WRITE_FAILED;
        return false;
    }

    controller->output.relay_on = false;
    controller->core_state.relay_on = false;
    return true;
}

static bool apply_controller_output(
    thermostat_controller_t *controller
)
{
    const bool requested_relay_state =
        controller->output.relay_on;

    if (controller->relay.write_relay(
            controller->relay.context,
            requested_relay_state
        )) {
        return true;
    }

    controller->actuator_fault_latched = true;
    controller->input.manual_relay_on = false;

    if (requested_relay_state &&
        controller->relay.write_relay(
            controller->relay.context,
            false
        )) {
        controller->output.relay_on = false;
        controller->core_state.relay_on = false;
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_RELAY_WRITE_FAILED;
        return false;
    }

    controller->output.relay_on = false;
    controller->core_state.relay_on = false;
    controller->last_status =
        THERMOSTAT_CONTROLLER_STATUS_SAFE_STATE_WRITE_FAILED;

    return false;
}

bool thermostat_controller_init(
    thermostat_controller_t *controller,
    const thermostat_config_t *config,
    thermostat_mode_t initial_mode,
    const thermostat_sensor_interface_t *sensor,
    const thermostat_relay_interface_t *relay
)
{
    if (controller == NULL) {
        return false;
    }

    *controller = (thermostat_controller_t){0};

    if (sensor == NULL ||
        relay == NULL ||
        sensor->read_environment == NULL ||
        relay->write_relay == NULL) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_INVALID_ARGUMENT;
        return false;
    }

    controller->sensor = *sensor;
    controller->relay = *relay;

    if (config != NULL) {
        controller->config = *config;
    }

    controller->input.mode = initial_mode;
    controller->input.manual_relay_on = false;
    controller->input.sensor_valid = false;
    controller->input.temperature_c = 0.0f;

    thermostat_init(&controller->core_state);

    controller->output.relay_on = false;
    controller->output.fault = THERMOSTAT_FAULT_NONE;

    /*
     * Request a safe physical output before accepting configuration.
     * A failed request blocks initialization until explicit rearm.
     */
    if (!controller->relay.write_relay(
            controller->relay.context,
            false
        )) {
        controller->actuator_fault_latched = true;
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_SAFE_STATE_WRITE_FAILED;
        return false;
    }

    if (config == NULL) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_INVALID_ARGUMENT;
        return false;
    }

    if (!thermostat_config_is_valid(&controller->config)) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_INVALID_CONFIGURATION;
        return false;
    }

    if (!is_valid_mode(initial_mode)) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_INVALID_MODE;
        return false;
    }

    controller->initialized = true;
    controller->last_status =
        THERMOSTAT_CONTROLLER_STATUS_OK;

    return true;
}

bool thermostat_controller_step(
    thermostat_controller_t *controller
)
{
    if (!controller_is_ready(controller)) {
        return false;
    }

    thermostat_environment_sample_t sample = {0};

    const bool sensor_read_succeeded =
        controller->sensor.read_environment(
            controller->sensor.context,
            &sample
        );

    controller->communication_available =
        sensor_read_succeeded;

    if (!sensor_read_succeeded) {
        sample.temperature_valid = false;
        sample.humidity_valid = false;
    }

    sample.temperature_valid =
        sensor_read_succeeded &&
        sample.temperature_valid &&
        isfinite(sample.temperature_c) &&
        sample.temperature_c >= -40.0f &&
        sample.temperature_c <= 125.0f;

    sample.humidity_valid =
        sensor_read_succeeded &&
        sample.humidity_valid &&
        isfinite(sample.relative_humidity_percent) &&
        sample.relative_humidity_percent >= 0.0f &&
        sample.relative_humidity_percent <= 100.0f;

    controller->environment = sample;

    controller->input.sensor_valid = sample.temperature_valid;

    if (sample.temperature_valid) {
        controller->input.temperature_c = sample.temperature_c;
    } else {
        controller->input.manual_relay_on = false;
    }

    const bool core_success = thermostat_step(
        &controller->config,
        &controller->input,
        &controller->core_state,
        &controller->output
    );

    if (!core_success) {
        (void)force_safe_output(controller);

        if (!controller->actuator_fault_latched) {
            controller->last_status =
                THERMOSTAT_CONTROLLER_STATUS_CORE_EXECUTION_FAILED;
        }

        return false;
    }

    if (!apply_controller_output(controller)) {
        return false;
    }

    if (!sensor_read_succeeded) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_SENSOR_READ_FAILED;
        return true;
    }

    if (!sample.temperature_valid) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_SENSOR_DATA_INVALID;
        return true;
    }

    if (!sample.humidity_valid) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_HUMIDITY_DATA_INVALID;
        return true;
    }

    controller->last_status =
        THERMOSTAT_CONTROLLER_STATUS_OK;

    return true;
}

bool thermostat_controller_set_configuration(
    thermostat_controller_t *controller,
    const thermostat_config_t *config
)
{
    if (!controller_is_ready(controller)) {
        return false;
    }

    if (config == NULL) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_INVALID_ARGUMENT;
        return false;
    }

    if (!thermostat_config_is_valid(config)) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_INVALID_CONFIGURATION;
        return false;
    }

    controller->config = *config;
    controller->last_status =
        THERMOSTAT_CONTROLLER_STATUS_OK;

    return true;
}

bool thermostat_controller_set_mode(
    thermostat_controller_t *controller,
    thermostat_mode_t mode
)
{
    if (!controller_is_ready(controller)) {
        return false;
    }

    if (!is_valid_mode(mode)) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_INVALID_MODE;
        return false;
    }

    controller->input.mode = mode;
    controller->input.manual_relay_on = false;

    controller->last_status =
        THERMOSTAT_CONTROLLER_STATUS_OK;

    return true;
}

bool thermostat_controller_set_manual_relay(
    thermostat_controller_t *controller,
    bool relay_on
)
{
    if (!controller_is_ready(controller)) {
        return false;
    }

    if (controller->input.mode != THERMOSTAT_MODE_MANUAL) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_INVALID_MODE;
        return false;
    }

    controller->input.manual_relay_on = relay_on;
    controller->last_status =
        THERMOSTAT_CONTROLLER_STATUS_OK;

    return true;
}

bool thermostat_controller_rearm_actuator(
    thermostat_controller_t *controller
)
{
    if (controller == NULL ||
        controller->relay.write_relay == NULL) {
        if (controller != NULL) {
            controller->last_status =
                THERMOSTAT_CONTROLLER_STATUS_NOT_INITIALIZED;
        }
        return false;
    }

    if (!controller->initialized &&
        !controller->actuator_fault_latched) {
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_NOT_INITIALIZED;
        return false;
    }

    if (!controller->relay.write_relay(
            controller->relay.context,
            false
        )) {
        controller->actuator_fault_latched = true;
        controller->output.relay_on = false;
        controller->core_state.relay_on = false;
        controller->input.manual_relay_on = false;
        controller->last_status =
            THERMOSTAT_CONTROLLER_STATUS_SAFE_STATE_WRITE_FAILED;
        return false;
    }

    controller->actuator_fault_latched = false;
    controller->output.relay_on = false;
    controller->core_state.relay_on = false;
    controller->input.manual_relay_on = false;

    if (!controller->initialized) {
        if (controller->sensor.read_environment == NULL ||
            !thermostat_config_is_valid(&controller->config) ||
            !is_valid_mode(controller->input.mode)) {
            controller->last_status =
                THERMOSTAT_CONTROLLER_STATUS_INVALID_ARGUMENT;
            controller->actuator_fault_latched = true;
            return false;
        }

        controller->initialized = true;
    }

    controller->last_status =
        THERMOSTAT_CONTROLLER_STATUS_OK;

    return true;
}

const thermostat_output_t *thermostat_controller_get_output(
    const thermostat_controller_t *controller
)
{
    if (controller == NULL || !controller->initialized) {
        return NULL;
    }

    return &controller->output;
}

const thermostat_environment_sample_t *
thermostat_controller_get_environment(
    const thermostat_controller_t *controller
)
{
    if (controller == NULL || !controller->initialized) {
        return NULL;
    }

    return &controller->environment;
}

bool thermostat_controller_is_communication_available(
    const thermostat_controller_t *controller
)
{
    return controller != NULL &&
           controller->initialized &&
           controller->communication_available;
}

thermostat_controller_status_t thermostat_controller_get_status(
    const thermostat_controller_t *controller
)
{
    if (controller == NULL) {
        return THERMOSTAT_CONTROLLER_STATUS_INVALID_ARGUMENT;
    }

    if (!controller->initialized &&
        controller->last_status == THERMOSTAT_CONTROLLER_STATUS_OK) {
        return THERMOSTAT_CONTROLLER_STATUS_NOT_INITIALIZED;
    }

    return controller->last_status;
}

bool thermostat_controller_has_actuator_fault(
    const thermostat_controller_t *controller
)
{
    return controller != NULL &&
           controller->actuator_fault_latched;
}
