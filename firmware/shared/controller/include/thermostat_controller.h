#ifndef THERMOSTAT_CONTROLLER_H
#define THERMOSTAT_CONTROLLER_H

#include "thermostat.h"
#include "thermostat_io.h"

#include <stdbool.h>

typedef enum {
    THERMOSTAT_CONTROLLER_STATUS_OK = 0,
    THERMOSTAT_CONTROLLER_STATUS_NOT_INITIALIZED,
    THERMOSTAT_CONTROLLER_STATUS_INVALID_ARGUMENT,
    THERMOSTAT_CONTROLLER_STATUS_INVALID_CONFIGURATION,
    THERMOSTAT_CONTROLLER_STATUS_INVALID_MODE,
    THERMOSTAT_CONTROLLER_STATUS_SENSOR_READ_FAILED,
    THERMOSTAT_CONTROLLER_STATUS_SENSOR_DATA_INVALID,
    THERMOSTAT_CONTROLLER_STATUS_HUMIDITY_DATA_INVALID,
    THERMOSTAT_CONTROLLER_STATUS_CORE_EXECUTION_FAILED,
    THERMOSTAT_CONTROLLER_STATUS_RELAY_WRITE_FAILED,
    THERMOSTAT_CONTROLLER_STATUS_SAFE_STATE_WRITE_FAILED,
    THERMOSTAT_CONTROLLER_STATUS_ACTUATOR_FAULT_LATCHED
} thermostat_controller_status_t;



typedef struct {
    thermostat_sensor_status_t previous_status;
    thermostat_sensor_status_t current_status;
} thermostat_sensor_status_event_t;

typedef struct {
    thermostat_config_t config;
    thermostat_input_t input;
    thermostat_environment_sample_t environment;
    thermostat_state_t core_state;
    /*
     * Latest controller decision.
     * This is not physical relay contact feedback.
     */
    thermostat_output_t output;

    thermostat_sensor_interface_t sensor;
    thermostat_relay_interface_t relay;

    thermostat_controller_status_t last_status;
    thermostat_sensor_status_t sensor_status;
    thermostat_sensor_error_t sensor_error;
    thermostat_sensor_status_event_t sensor_status_event;

    bool initialized;
    bool communication_available;
    bool actuator_fault_latched;
    bool sensor_status_event_pending;
} thermostat_controller_t;

bool thermostat_controller_init(
    thermostat_controller_t *controller,
    const thermostat_config_t *config,
    thermostat_mode_t initial_mode,
    const thermostat_sensor_interface_t *sensor,
    const thermostat_relay_interface_t *relay
);

/*
 * Returns false when core execution or actuator output fails.
 * Sensor faults are processed as safe cycles and reported through
 * the controller status and Thermostat Core output.
 */
bool thermostat_controller_step(
    thermostat_controller_t *controller
);

bool thermostat_controller_set_configuration(
    thermostat_controller_t *controller,
    const thermostat_config_t *config
);

bool thermostat_controller_set_mode(
    thermostat_controller_t *controller,
    thermostat_mode_t mode
);

bool thermostat_controller_set_manual_relay(
    thermostat_controller_t *controller,
    bool relay_on
);

bool thermostat_controller_rearm_actuator(
    thermostat_controller_t *controller
);

const thermostat_output_t *thermostat_controller_get_output(
    const thermostat_controller_t *controller
);

const thermostat_environment_sample_t *
thermostat_controller_get_environment(
    const thermostat_controller_t *controller
);

bool thermostat_controller_is_communication_available(
    const thermostat_controller_t *controller
);

thermostat_controller_status_t thermostat_controller_get_status(
    const thermostat_controller_t *controller
);

thermostat_sensor_status_t thermostat_controller_get_sensor_status(
    const thermostat_controller_t *controller
);

thermostat_sensor_error_t thermostat_controller_get_sensor_error(
    const thermostat_controller_t *controller
);

/*
 * Returns and consumes one pending sensor status transition.
 * Repeated samples in the same state do not generate repeated events.
 */
bool thermostat_controller_take_sensor_status_event(
    thermostat_controller_t *controller,
    thermostat_sensor_status_event_t *event
);

bool thermostat_controller_has_actuator_fault(
    const thermostat_controller_t *controller
);

#endif
