#include "thermostat_controller.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned int tests_run = 0U;
static unsigned int tests_failed = 0U;

#define CHECK(condition) do { \
    tests_run++; \
    if (!(condition)) { \
        tests_failed++; \
        printf("FAIL: %s (line %d)\n", #condition, __LINE__); \
    } \
} while (0)

typedef struct {
    bool communication_available;
    bool temperature_valid;
    bool humidity_valid;
    float temperature_c;
    float relative_humidity_percent;
    unsigned int read_calls;
} fake_sensor_t;

typedef struct {
    bool fail_on_on;
    bool fail_on_off;
    bool relay_state;
    unsigned int write_calls;
} fake_relay_t;

static thermostat_config_t default_config(void)
{
    thermostat_config_t config = {
        .target_temperature_c = 24.0f,
        .differential_c = 1.0f
    };

    return config;
}

static bool fake_sensor_read_environment(
    void *context,
    thermostat_environment_sample_t *sample
)
{
    fake_sensor_t *sensor = context;

    if (sensor == NULL || sample == NULL) {
        return false;
    }

    sensor->read_calls++;

    if (!sensor->communication_available) {
        return false;
    }

    sample->temperature_c = sensor->temperature_c;
    sample->relative_humidity_percent =
        sensor->relative_humidity_percent;
    sample->temperature_valid = sensor->temperature_valid;
    sample->humidity_valid = sensor->humidity_valid;

    return true;
}

static bool fake_relay_write(
    void *context,
    bool relay_on
)
{
    fake_relay_t *relay = context;

    if (relay == NULL) {
        return false;
    }

    relay->write_calls++;

    if ((relay_on && relay->fail_on_on) ||
        (!relay_on && relay->fail_on_off)) {
        return false;
    }

    relay->relay_state = relay_on;
    return true;
}

static bool initialize_fixture(
    thermostat_controller_t *controller,
    fake_sensor_t *sensor,
    fake_relay_t *relay,
    thermostat_mode_t mode
)
{
    const thermostat_config_t config = default_config();

    thermostat_sensor_interface_t sensor_interface = {
        .context = sensor,
        .read_environment = fake_sensor_read_environment
    };

    thermostat_relay_interface_t relay_interface = {
        .context = relay,
        .write_relay = fake_relay_write
    };

    return thermostat_controller_init(
        controller,
        &config,
        mode,
        &sensor_interface,
        &relay_interface
    );
}

static void prepare_fixture(
    fake_sensor_t *sensor,
    fake_relay_t *relay
)
{
    *sensor = (fake_sensor_t) {
        .communication_available = true,
        .temperature_valid = true,
        .humidity_valid = true,
        .temperature_c = 22.0f,
        .relative_humidity_percent = 45.0f,
        .read_calls = 0U
    };

    *relay = (fake_relay_t) {
        .fail_on_on = false,
        .fail_on_off = false,
        .relay_state = true,
        .write_calls = 0U
    };
}

static void test_initialization_starts_with_relay_off(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    CHECK(controller.initialized);
    CHECK(!relay.relay_state);
    CHECK(relay.write_calls == 1U);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_OK);
}

static void test_null_and_invalid_initialization_arguments(void)
{
    thermostat_controller_t controller = {0};
    fake_sensor_t sensor;
    fake_relay_t relay;
    thermostat_config_t config = default_config();

    prepare_fixture(&sensor, &relay);

    thermostat_sensor_interface_t sensor_interface = {
        .context = &sensor,
        .read_environment = fake_sensor_read_environment
    };

    thermostat_relay_interface_t relay_interface = {
        .context = &relay,
        .write_relay = fake_relay_write
    };

    CHECK(!thermostat_controller_init(
        NULL, &config, THERMOSTAT_MODE_AUTO,
        &sensor_interface, &relay_interface
    ));

    CHECK(!thermostat_controller_init(
        &controller, NULL, THERMOSTAT_MODE_AUTO,
        &sensor_interface, &relay_interface
    ));

    CHECK(!thermostat_controller_init(
        &controller, &config, THERMOSTAT_MODE_AUTO,
        NULL, &relay_interface
    ));

    CHECK(!thermostat_controller_init(
        &controller, &config, THERMOSTAT_MODE_AUTO,
        &sensor_interface, NULL
    ));

    sensor_interface.read_environment = NULL;

    CHECK(!thermostat_controller_init(
        &controller, &config, THERMOSTAT_MODE_AUTO,
        &sensor_interface, &relay_interface
    ));

    sensor_interface.read_environment = fake_sensor_read_environment;
    relay_interface.write_relay = NULL;

    CHECK(!thermostat_controller_init(
        &controller, &config, THERMOSTAT_MODE_AUTO,
        &sensor_interface, &relay_interface
    ));
}

static void test_invalid_configuration_and_mode_are_rejected(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;
    thermostat_config_t config = default_config();

    prepare_fixture(&sensor, &relay);
    config.differential_c = 0.0f;


    thermostat_sensor_interface_t sensor_interface = {
        .context = &sensor,
        .read_environment = fake_sensor_read_environment
    };

    thermostat_relay_interface_t relay_interface = {
        .context = &relay,
        .write_relay = fake_relay_write
    };

    CHECK(!thermostat_controller_init(
        &controller,
        &config,
        THERMOSTAT_MODE_AUTO,
        &sensor_interface,
        &relay_interface
    ));
    CHECK(!relay.relay_state);
    CHECK(relay.write_calls == 1U);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_INVALID_CONFIGURATION);

    config = default_config();
    relay.relay_state = true;

    CHECK(!thermostat_controller_init(
        &controller,
        &config,
        (thermostat_mode_t)99,
        &sensor_interface,
        &relay_interface
    ));
    CHECK(!relay.relay_state);
    CHECK(relay.write_calls == 2U);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_INVALID_MODE);
}

static void test_initial_relay_failure_can_be_rearmed(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);
    relay.fail_on_off = true;

    CHECK(!initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    CHECK(!controller.initialized);
    CHECK(thermostat_controller_has_actuator_fault(&controller));
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_SAFE_STATE_WRITE_FAILED);

    relay.fail_on_off = false;

    CHECK(thermostat_controller_rearm_actuator(&controller));
    CHECK(controller.initialized);
    CHECK(!thermostat_controller_has_actuator_fault(&controller));
    CHECK(!relay.relay_state);
    CHECK(thermostat_controller_step(&controller));
}

static void test_automatic_control_and_hysteresis(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    sensor.temperature_c = 25.0f;
    CHECK(thermostat_controller_step(&controller));
    CHECK(controller.output.relay_on);
    CHECK(relay.relay_state);

    sensor.temperature_c = 24.0f;
    CHECK(thermostat_controller_step(&controller));
    CHECK(controller.output.relay_on);

    sensor.temperature_c = 23.0f;
    CHECK(thermostat_controller_step(&controller));
    CHECK(!controller.output.relay_on);
    CHECK(!relay.relay_state);
}

static void test_manual_control(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_MANUAL
    ));

    CHECK(thermostat_controller_set_manual_relay(
        &controller, true
    ));

    CHECK(thermostat_controller_step(&controller));
    CHECK(controller.output.relay_on);
    CHECK(relay.relay_state);

    CHECK(thermostat_controller_set_manual_relay(
        &controller, false
    ));

    CHECK(thermostat_controller_step(&controller));
    CHECK(!controller.output.relay_on);
    CHECK(!relay.relay_state);

    CHECK(thermostat_controller_set_manual_relay(
        &controller, true
    ));
    CHECK(thermostat_controller_step(&controller));
    CHECK(relay.relay_state);
}

static void test_manual_command_is_rejected_in_auto_mode(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    CHECK(!thermostat_controller_set_manual_relay(
        &controller, true
    ));

    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_INVALID_MODE);
}

static void test_sensor_read_failure_forces_safe_output(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_MANUAL
    ));

    CHECK(!thermostat_controller_is_communication_available(
        &controller
    ));

    CHECK(thermostat_controller_set_manual_relay(
        &controller, true
    ));
    CHECK(thermostat_controller_step(&controller));
    CHECK(relay.relay_state);
    CHECK(thermostat_controller_is_communication_available(
        &controller
    ));

    sensor.communication_available = false;

    CHECK(thermostat_controller_step(&controller));
    CHECK(!thermostat_controller_is_communication_available(
        &controller
    ));
    CHECK(!relay.relay_state);
    CHECK(!controller.output.relay_on);
    CHECK(!controller.input.manual_relay_on);
    CHECK(controller.output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_SENSOR_READ_FAILED);

    sensor.communication_available = true;
    sensor.temperature_c = 22.0f;

    CHECK(thermostat_controller_step(&controller));
    CHECK(thermostat_controller_is_communication_available(
        &controller
    ));
    CHECK(!relay.relay_state);
    CHECK(!controller.output.relay_on);

    CHECK(thermostat_controller_set_manual_relay(
        &controller, true
    ));
    CHECK(thermostat_controller_step(&controller));
    CHECK(relay.relay_state);
}

static void test_invalid_sensor_value_forces_safe_output(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    sensor.temperature_c = NAN;

    CHECK(thermostat_controller_step(&controller));
    CHECK(!relay.relay_state);
    CHECK(!controller.output.relay_on);
    CHECK(controller.output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_SENSOR_DATA_INVALID);
}


static void test_invalid_humidity_does_not_interrupt_temperature_control(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    sensor.temperature_c = 25.0f;
    sensor.relative_humidity_percent = NAN;
    sensor.humidity_valid = true;

    CHECK(thermostat_controller_step(&controller));
    CHECK(controller.output.relay_on);
    CHECK(relay.relay_state);

    const thermostat_environment_sample_t *environment =
        thermostat_controller_get_environment(&controller);

    CHECK(environment != NULL);
    CHECK(thermostat_controller_is_communication_available(
        &controller
    ));
    CHECK(environment->temperature_valid);
    CHECK(!environment->humidity_valid);
    CHECK(environment->temperature_c == 25.0f);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_HUMIDITY_DATA_INVALID);

    sensor.temperature_c = 23.0f;
    sensor.relative_humidity_percent = 55.0f;

    CHECK(thermostat_controller_step(&controller));
    CHECK(!relay.relay_state);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_OK);

    environment = thermostat_controller_get_environment(&controller);
    CHECK(environment->humidity_valid);
    CHECK(environment->relative_humidity_percent == 55.0f);
}

static void test_humidity_outside_range_is_invalid(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    sensor.temperature_c = 22.0f;
    sensor.relative_humidity_percent = 101.0f;

    CHECK(thermostat_controller_step(&controller));
    CHECK(!relay.relay_state);

    const thermostat_environment_sample_t *environment =
        thermostat_controller_get_environment(&controller);

    CHECK(environment->temperature_valid);
    CHECK(!environment->humidity_valid);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_HUMIDITY_DATA_INVALID);
}

static void test_sensor_transport_failure_invalidates_both_measurements(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    sensor.temperature_c = 25.0f;
    CHECK(thermostat_controller_step(&controller));
    CHECK(relay.relay_state);

    sensor.communication_available = false;

    CHECK(thermostat_controller_step(&controller));
    CHECK(!relay.relay_state);

    const thermostat_environment_sample_t *environment =
        thermostat_controller_get_environment(&controller);

    CHECK(environment != NULL);
    CHECK(!thermostat_controller_is_communication_available(
        &controller
    ));
    CHECK(!environment->temperature_valid);
    CHECK(!environment->humidity_valid);
    CHECK(controller.output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_SENSOR_READ_FAILED);
}

static void test_relay_on_failure_attempts_safe_off_and_latches(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_MANUAL
    ));

    CHECK(thermostat_controller_set_manual_relay(
        &controller, true
    ));

    relay.fail_on_on = true;

    const unsigned int writes_before =
        relay.write_calls;

    CHECK(!thermostat_controller_step(&controller));
    CHECK(relay.write_calls == writes_before + 2U);
    CHECK(!relay.relay_state);
    CHECK(!controller.output.relay_on);
    CHECK(thermostat_controller_has_actuator_fault(&controller));
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_RELAY_WRITE_FAILED);

    const unsigned int reads_before = sensor.read_calls;

    CHECK(!thermostat_controller_step(&controller));
    CHECK(sensor.read_calls == reads_before);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_ACTUATOR_FAULT_LATCHED);

    relay.fail_on_on = false;

    CHECK(thermostat_controller_rearm_actuator(&controller));
    CHECK(!thermostat_controller_has_actuator_fault(&controller));
    CHECK(!relay.relay_state);

    CHECK(thermostat_controller_step(&controller));
    CHECK(!relay.relay_state);
}

static void test_relay_off_failure_latches_until_rearm(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_MANUAL
    ));

    CHECK(thermostat_controller_set_manual_relay(
        &controller, true
    ));
    CHECK(thermostat_controller_step(&controller));
    CHECK(relay.relay_state);

    CHECK(thermostat_controller_set_manual_relay(
        &controller, false
    ));

    relay.fail_on_off = true;

    CHECK(!thermostat_controller_step(&controller));
    CHECK(relay.relay_state);
    CHECK(!controller.output.relay_on);
    CHECK(thermostat_controller_has_actuator_fault(&controller));
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_SAFE_STATE_WRITE_FAILED);

    relay.fail_on_off = false;

    CHECK(thermostat_controller_rearm_actuator(&controller));
    CHECK(!relay.relay_state);
    CHECK(!thermostat_controller_has_actuator_fault(&controller));
}

static void test_configuration_update_is_validated(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;
    thermostat_config_t config = default_config();

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    config.target_temperature_c = 20.0f;

    CHECK(thermostat_controller_set_configuration(
        &controller, &config
    ));
    CHECK(controller.config.target_temperature_c == 20.0f);

    config.differential_c = -1.0f;

    CHECK(!thermostat_controller_set_configuration(
        &controller, &config
    ));
    CHECK(controller.config.differential_c == 1.0f);

    CHECK(!thermostat_controller_set_configuration(
        &controller, NULL
    ));
}

static void test_mode_update_is_validated(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    CHECK(thermostat_controller_set_mode(
        &controller, THERMOSTAT_MODE_MANUAL
    ));
    CHECK(controller.input.mode == THERMOSTAT_MODE_MANUAL);
    CHECK(!controller.input.manual_relay_on);

    CHECK(!thermostat_controller_set_mode(
        &controller, (thermostat_mode_t)99
    ));
}


static void test_failed_on_and_failed_safe_off_latch_actuator(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_MANUAL
    ));

    CHECK(thermostat_controller_set_manual_relay(
        &controller, true
    ));

    relay.fail_on_on = true;
    relay.fail_on_off = true;

    const unsigned int writes_before = relay.write_calls;

    CHECK(!thermostat_controller_step(&controller));
    CHECK(relay.write_calls == writes_before + 2U);
    CHECK(!relay.relay_state);
    CHECK(!controller.output.relay_on);
    CHECK(thermostat_controller_has_actuator_fault(&controller));
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_SAFE_STATE_WRITE_FAILED);

    relay.fail_on_on = false;
    relay.fail_on_off = false;

    CHECK(thermostat_controller_rearm_actuator(&controller));
    CHECK(!thermostat_controller_has_actuator_fault(&controller));
    CHECK(!relay.relay_state);
}

static void test_sensor_fault_with_failed_relay_off_latches_actuator(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_MANUAL
    ));

    CHECK(thermostat_controller_set_manual_relay(
        &controller, true
    ));
    CHECK(thermostat_controller_step(&controller));
    CHECK(relay.relay_state);

    sensor.communication_available = false;
    relay.fail_on_off = true;

    CHECK(!thermostat_controller_step(&controller));
    CHECK(relay.relay_state);
    CHECK(!controller.output.relay_on);
    CHECK(controller.output.fault == THERMOSTAT_FAULT_SENSOR_INVALID);
    CHECK(thermostat_controller_has_actuator_fault(&controller));
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_SAFE_STATE_WRITE_FAILED);

    sensor.communication_available = true;
    relay.fail_on_off = false;

    CHECK(thermostat_controller_rearm_actuator(&controller));
    CHECK(!relay.relay_state);
    CHECK(!thermostat_controller_has_actuator_fault(&controller));

    CHECK(thermostat_controller_step(&controller));
    CHECK(!relay.relay_state);

    CHECK(thermostat_controller_set_manual_relay(
        &controller, true
    ));
    CHECK(thermostat_controller_step(&controller));
    CHECK(relay.relay_state);
}

static void test_getters_and_uninitialized_operations(void)
{
    thermostat_controller_t controller = {0};

    CHECK(thermostat_controller_get_output(&controller) == NULL);
    CHECK(thermostat_controller_get_environment(&controller) == NULL);
    CHECK(thermostat_controller_get_status(&controller) ==
          THERMOSTAT_CONTROLLER_STATUS_NOT_INITIALIZED);
    CHECK(!thermostat_controller_has_actuator_fault(&controller));
    CHECK(thermostat_controller_get_output(NULL) == NULL);
    CHECK(thermostat_controller_get_environment(NULL) == NULL);
    CHECK(thermostat_controller_has_actuator_fault(NULL) == false);
    CHECK(thermostat_controller_get_status(NULL) ==
          THERMOSTAT_CONTROLLER_STATUS_INVALID_ARGUMENT);
    CHECK(!thermostat_controller_step(&controller));
    CHECK(!thermostat_controller_rearm_actuator(&controller));
    CHECK(!thermostat_controller_set_mode(
        &controller, THERMOSTAT_MODE_AUTO
    ));
}

static void test_sensor_lifecycle_and_transition_events(void)
{
    thermostat_controller_t controller;
    fake_sensor_t sensor;
    fake_relay_t relay;
    thermostat_sensor_status_event_t event;

    prepare_fixture(&sensor, &relay);

    CHECK(initialize_fixture(
        &controller,
        &sensor,
        &relay,
        THERMOSTAT_MODE_AUTO
    ));

    CHECK(thermostat_controller_get_sensor_status(&controller) ==
          THERMOSTAT_SENSOR_STATUS_INITIALIZING);
    CHECK(thermostat_controller_get_sensor_error(&controller) ==
          THERMOSTAT_SENSOR_ERROR_NONE);
    CHECK(!thermostat_controller_take_sensor_status_event(
        &controller, &event
    ));

    CHECK(thermostat_controller_step(&controller));
    CHECK(thermostat_controller_get_sensor_status(&controller) ==
          THERMOSTAT_SENSOR_STATUS_ONLINE);
    CHECK(thermostat_controller_get_sensor_error(&controller) ==
          THERMOSTAT_SENSOR_ERROR_NONE);

    CHECK(thermostat_controller_take_sensor_status_event(
        &controller, &event
    ));
    CHECK(event.previous_status ==
          THERMOSTAT_SENSOR_STATUS_INITIALIZING);
    CHECK(event.current_status ==
          THERMOSTAT_SENSOR_STATUS_ONLINE);
    CHECK(!thermostat_controller_take_sensor_status_event(
        &controller, &event
    ));

    sensor.communication_available = false;

    CHECK(thermostat_controller_step(&controller));
    CHECK(thermostat_controller_get_sensor_status(&controller) ==
          THERMOSTAT_SENSOR_STATUS_OFFLINE);
    CHECK(thermostat_controller_get_sensor_error(&controller) ==
          THERMOSTAT_SENSOR_ERROR_COMMUNICATION);

    CHECK(thermostat_controller_take_sensor_status_event(
        &controller, &event
    ));
    CHECK(event.previous_status ==
          THERMOSTAT_SENSOR_STATUS_ONLINE);
    CHECK(event.current_status ==
          THERMOSTAT_SENSOR_STATUS_OFFLINE);

    /* Repeated failed reads must not generate repeated transitions. */
    CHECK(thermostat_controller_step(&controller));
    CHECK(!thermostat_controller_take_sensor_status_event(
        &controller, &event
    ));

    sensor.communication_available = true;
    sensor.temperature_valid = false;

    CHECK(thermostat_controller_step(&controller));
    CHECK(thermostat_controller_get_sensor_status(&controller) ==
          THERMOSTAT_SENSOR_STATUS_ERROR);
    CHECK(thermostat_controller_get_sensor_error(&controller) ==
          THERMOSTAT_SENSOR_ERROR_TEMPERATURE_REPORTED_INVALID);

    CHECK(thermostat_controller_take_sensor_status_event(
        &controller, &event
    ));
    CHECK(event.previous_status ==
          THERMOSTAT_SENSOR_STATUS_OFFLINE);
    CHECK(event.current_status ==
          THERMOSTAT_SENSOR_STATUS_ERROR);

    sensor.temperature_valid = true;

    CHECK(thermostat_controller_step(&controller));
    CHECK(thermostat_controller_get_sensor_status(&controller) ==
          THERMOSTAT_SENSOR_STATUS_ONLINE);
    CHECK(thermostat_controller_get_sensor_error(&controller) ==
          THERMOSTAT_SENSOR_ERROR_NONE);

    CHECK(thermostat_controller_take_sensor_status_event(
        &controller, &event
    ));
    CHECK(event.previous_status ==
          THERMOSTAT_SENSOR_STATUS_ERROR);
    CHECK(event.current_status ==
          THERMOSTAT_SENSOR_STATUS_ONLINE);

    /* Humidity can fail while temperature control remains available. */
    sensor.humidity_valid = false;

    CHECK(thermostat_controller_step(&controller));
    CHECK(thermostat_controller_get_sensor_status(&controller) ==
          THERMOSTAT_SENSOR_STATUS_ONLINE);
    CHECK(thermostat_controller_get_sensor_error(&controller) ==
          THERMOSTAT_SENSOR_ERROR_HUMIDITY_REPORTED_INVALID);
    CHECK(!thermostat_controller_take_sensor_status_event(
        &controller, &event
    ));
}

int main(void)
{
    test_initialization_starts_with_relay_off();
    test_null_and_invalid_initialization_arguments();
    test_invalid_configuration_and_mode_are_rejected();
    test_initial_relay_failure_can_be_rearmed();
    test_automatic_control_and_hysteresis();
    test_manual_control();
    test_manual_command_is_rejected_in_auto_mode();
    test_sensor_read_failure_forces_safe_output();
    test_invalid_sensor_value_forces_safe_output();
    test_invalid_humidity_does_not_interrupt_temperature_control();
    test_humidity_outside_range_is_invalid();
    test_sensor_transport_failure_invalidates_both_measurements();
    test_relay_on_failure_attempts_safe_off_and_latches();
    test_relay_off_failure_latches_until_rearm();
    test_configuration_update_is_validated();
    test_mode_update_is_validated();
    test_failed_on_and_failed_safe_off_latch_actuator();
    test_sensor_fault_with_failed_relay_off_latches_actuator();
    test_getters_and_uninitialized_operations();
    test_sensor_lifecycle_and_transition_events();

    printf("\nThermostat Controller: %u checks, %u failures\n",
           tests_run, tests_failed);

    return tests_failed == 0U ? EXIT_SUCCESS : EXIT_FAILURE;
}
