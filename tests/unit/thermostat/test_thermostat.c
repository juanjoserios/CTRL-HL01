#include "thermostat.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned int tests_run = 0;
static unsigned int tests_failed = 0;

#define CHECK(condition)                                      \
    do {                                                      \
        tests_run++;                                          \
        if (!(condition)) {                                   \
            tests_failed++;                                   \
            printf("FAIL: %s:%d: %s\n",                       \
                   __FILE__, __LINE__, #condition);           \
        }                                                     \
    } while (0)

static thermostat_config_t default_config(void)
{
    thermostat_config_t config = {
        .target_temperature_c = 24.0f,
        .differential_c = 1.0f
    };

    return config;
}

static thermostat_input_t default_input(void)
{
    thermostat_input_t input = {
        .mode = THERMOSTAT_MODE_AUTO,
        .manual_relay_on = false,
        .sensor_valid = true,
        .temperature_c = 24.0f
    };

    return input;
}

static void test_initial_state_is_off(void)
{
    thermostat_state_t state = { .relay_on = true };

    thermostat_init(&state);

    CHECK(state.relay_on == false);
}

static void test_initialization_accepts_null(void)
{
    thermostat_init(NULL);
    CHECK(true);
}

static void test_configuration_defaults_are_valid(void)
{
    thermostat_config_t config = default_config();

    CHECK(thermostat_config_is_valid(&config));
}

static void test_null_configuration_is_invalid(void)
{
    CHECK(!thermostat_config_is_valid(NULL));
}

static void test_relay_turns_on_at_upper_threshold(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = false };
    thermostat_output_t output;

    input.temperature_c = 25.0f;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);
    CHECK(output.fault == THERMOSTAT_FAULT_NONE);
}

static void test_relay_stays_off_below_upper_threshold(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = false };
    thermostat_output_t output;

    input.temperature_c = 24.9f;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
}

static void test_hysteresis_preserves_on_state(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.temperature_c = 24.0f;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);
}

static void test_hysteresis_preserves_off_state(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = false };
    thermostat_output_t output;

    input.temperature_c = 24.5f;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
}

static void test_relay_turns_off_at_lower_threshold(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.temperature_c = 23.0f;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
}

static void test_manual_mode_turns_relay_on(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = false };
    thermostat_output_t output;

    input.mode = THERMOSTAT_MODE_MANUAL;
    input.manual_relay_on = true;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);
}

static void test_manual_mode_turns_relay_off(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.mode = THERMOSTAT_MODE_MANUAL;
    input.manual_relay_on = false;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
}

static void test_sensor_fault_overrides_manual_mode(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.mode = THERMOSTAT_MODE_MANUAL;
    input.manual_relay_on = true;
    input.sensor_valid = false;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
    CHECK(output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
}

static void test_manual_request_requires_rearm_after_sensor_fault(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = false };
    thermostat_output_t output;

    input.mode = THERMOSTAT_MODE_MANUAL;
    input.manual_relay_on = true;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);

    input.sensor_valid = false;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
    CHECK(state.manual_rearm_required);
    CHECK(output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);

    input.sensor_valid = true;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
    CHECK(state.manual_rearm_required);

    input.manual_relay_on = false;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
    CHECK(!state.manual_rearm_required);

    input.manual_relay_on = true;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);
}

static void test_invalid_sensor_forces_relay_off(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.sensor_valid = false;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
    CHECK(output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
}

static void test_nan_temperature_is_rejected(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.temperature_c = NAN;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
    CHECK(output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
}

static void test_infinite_temperature_is_rejected(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.temperature_c = INFINITY;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
    CHECK(output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
}

static void test_temperature_below_sensor_range_is_rejected(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.temperature_c = -40.1f;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
    CHECK(output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
}

static void test_temperature_above_sensor_range_is_rejected(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.temperature_c = 125.1f;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
    CHECK(output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
}

static void test_sensor_range_boundaries_are_accepted(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = false };
    thermostat_output_t output;

    input.temperature_c = -40.0f;
    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.fault == THERMOSTAT_FAULT_NONE);

    input.temperature_c = 125.0f;
    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.fault == THERMOSTAT_FAULT_NONE);
    CHECK(output.relay_on);
}

static void test_invalid_differential_is_rejected(void)
{
    thermostat_config_t config = default_config();

    config.differential_c = 0.0f;
    CHECK(!thermostat_config_is_valid(&config));

    config.differential_c = -1.0f;
    CHECK(!thermostat_config_is_valid(&config));

    config.differential_c = 11.0f;
    CHECK(!thermostat_config_is_valid(&config));
}

static void test_non_finite_configuration_is_rejected(void)
{
    thermostat_config_t config = default_config();

    config.target_temperature_c = NAN;
    CHECK(!thermostat_config_is_valid(&config));

    config = default_config();
    config.differential_c = INFINITY;
    CHECK(!thermostat_config_is_valid(&config));
}

static void test_configuration_outside_sensor_range_is_rejected(void)
{
    thermostat_config_t config = default_config();

    config.target_temperature_c = -40.0f;
    CHECK(!thermostat_config_is_valid(&config));

    config = default_config();
    config.target_temperature_c = 125.0f;
    CHECK(!thermostat_config_is_valid(&config));
}

static void test_invalid_configuration_forces_relay_off(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    config.differential_c = 0.0f;

    CHECK(!thermostat_step(&config, &input, &state, &output));
    CHECK(!state.relay_on);
    CHECK(!output.relay_on);
    CHECK(output.fault == THERMOSTAT_FAULT_CONFIG_INVALID);
}

static void test_invalid_mode_is_rejected(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    input.mode = (thermostat_mode_t)99;

    CHECK(!thermostat_step(&config, &input, &state, &output));
    CHECK(!state.relay_on);
    CHECK(!output.relay_on);
    CHECK(output.fault == THERMOSTAT_FAULT_MODE_INVALID);
}

static void test_null_input_forces_safe_state(void)
{
    thermostat_config_t config = default_config();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    CHECK(!thermostat_step(&config, NULL, &state, &output));
    CHECK(!state.relay_on);
    CHECK(!output.relay_on);
}

static void test_null_configuration_forces_safe_state(void)
{
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };
    thermostat_output_t output;

    CHECK(!thermostat_step(NULL, &input, &state, &output));
    CHECK(!state.relay_on);
    CHECK(!output.relay_on);
}

static void test_null_state_is_rejected(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_output_t output;

    CHECK(!thermostat_step(&config, &input, NULL, &output));
    CHECK(!output.relay_on);
}

static void test_null_output_is_rejected(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = true };

    CHECK(!thermostat_step(&config, &input, &state, NULL));
}

static void test_complete_temperature_sequence(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = false };
    thermostat_output_t output;

    input.temperature_c = 25.0f;
    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);

    input.temperature_c = 24.5f;
    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);

    input.temperature_c = 23.5f;
    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);

    input.temperature_c = 23.0f;
    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);

    input.temperature_c = 24.0f;
    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);

    input.temperature_c = 25.0f;
    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);
}

static void test_mode_transition_manual_to_auto(void)
{
    thermostat_config_t config = default_config();
    thermostat_input_t input = default_input();
    thermostat_state_t state = { .relay_on = false };
    thermostat_output_t output;

    input.mode = THERMOSTAT_MODE_MANUAL;
    input.manual_relay_on = true;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);

    input.mode = THERMOSTAT_MODE_AUTO;
    input.temperature_c = 24.0f;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(output.relay_on);

    input.temperature_c = 23.0f;

    CHECK(thermostat_step(&config, &input, &state, &output));
    CHECK(!output.relay_on);
}

int main(void)
{
    test_initial_state_is_off();
    test_initialization_accepts_null();
    test_configuration_defaults_are_valid();
    test_null_configuration_is_invalid();
    test_relay_turns_on_at_upper_threshold();
    test_relay_stays_off_below_upper_threshold();
    test_hysteresis_preserves_on_state();
    test_hysteresis_preserves_off_state();
    test_relay_turns_off_at_lower_threshold();
    test_manual_mode_turns_relay_on();
    test_manual_mode_turns_relay_off();
    test_sensor_fault_overrides_manual_mode();
    test_manual_request_requires_rearm_after_sensor_fault();
    test_invalid_sensor_forces_relay_off();
    test_nan_temperature_is_rejected();
    test_infinite_temperature_is_rejected();
    test_temperature_below_sensor_range_is_rejected();
    test_temperature_above_sensor_range_is_rejected();
    test_sensor_range_boundaries_are_accepted();
    test_invalid_differential_is_rejected();
    test_non_finite_configuration_is_rejected();
    test_configuration_outside_sensor_range_is_rejected();
    test_invalid_configuration_forces_relay_off();
    test_invalid_mode_is_rejected();
    test_null_input_forces_safe_state();
    test_null_configuration_forces_safe_state();
    test_null_state_is_rejected();
    test_null_output_is_rejected();
    test_complete_temperature_sequence();
    test_mode_transition_manual_to_auto();

    printf("\nThermostat Core: %u checks, %u failures\n",
           tests_run, tests_failed);

    return tests_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
