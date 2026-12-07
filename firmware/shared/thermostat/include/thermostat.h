#ifndef THERMOSTAT_H
#define THERMOSTAT_H

#include <stdbool.h>

typedef enum {
    THERMOSTAT_MODE_AUTO = 0,
    THERMOSTAT_MODE_MANUAL
} thermostat_mode_t;

typedef enum {
    THERMOSTAT_FAULT_NONE = 0,
    THERMOSTAT_FAULT_SENSOR_INVALID,
    THERMOSTAT_FAULT_CONFIG_INVALID,
    THERMOSTAT_FAULT_MODE_INVALID
} thermostat_fault_t;

typedef struct {
    float target_temperature_c;
    float differential_c;
} thermostat_config_t;

typedef struct {
    thermostat_mode_t mode;
    bool manual_relay_on;
    bool sensor_valid;
    float temperature_c;
} thermostat_input_t;

typedef struct {
    bool relay_on;
    thermostat_fault_t fault;
} thermostat_output_t;

typedef struct {
    bool relay_on;
    bool manual_rearm_required;
} thermostat_state_t;

void thermostat_init(thermostat_state_t *state);

bool thermostat_config_is_valid(
    const thermostat_config_t *config
);

bool thermostat_step(
    const thermostat_config_t *config,
    const thermostat_input_t *input,
    thermostat_state_t *state,
    thermostat_output_t *output
);

#endif
