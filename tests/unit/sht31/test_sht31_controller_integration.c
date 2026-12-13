#include "thermostat_controller.h"
#include "sht31_sensor_adapter.h"
#include "mock_i2c_master.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    bool relay_state;
    unsigned int write_calls;
} integration_relay_t;

typedef struct {
    sht31_sensor_adapter_t adapter;
    thermostat_controller_t controller;
    thermostat_sensor_interface_t sensor_interface;
    thermostat_relay_interface_t relay_interface;
    integration_relay_t relay;
} integration_fixture_t;

static bool integration_relay_write(
    void *context,
    bool relay_on
)
{
    integration_relay_t *relay = context;

    if (relay == NULL) {
        return false;
    }

    relay->write_calls++;
    relay->relay_state = relay_on;

    return true;
}

static void create_frame(
    uint16_t raw_temperature,
    uint16_t raw_humidity,
    uint8_t frame[6]
)
{
    frame[0] = (uint8_t)(raw_temperature >> 8U);
    frame[1] = (uint8_t)(raw_temperature & 0xFFU);
    frame[2] = sht31_crc8(frame, 2U);

    frame[3] = (uint8_t)(raw_humidity >> 8U);
    frame[4] = (uint8_t)(raw_humidity & 0xFFU);
    frame[5] = sht31_crc8(&frame[3], 2U);
}

static void publish_measurement(
    uint16_t raw_temperature,
    uint16_t raw_humidity,
    bool temperature_crc_error,
    bool humidity_crc_error
)
{
    uint8_t frame[6];

    create_frame(raw_temperature, raw_humidity, frame);

    if (temperature_crc_error) {
        frame[2] ^= 0x01U;
    }

    if (humidity_crc_error) {
        frame[5] ^= 0x01U;
    }

    mock_i2c_set_receive_data(frame, sizeof(frame));
}

static bool initialize_fixture(
    integration_fixture_t *fixture
)
{
    if (fixture == NULL) {
        return false;
    }

    memset(fixture, 0, sizeof(*fixture));
    mock_i2c_reset();

    if (sht31_sensor_adapter_init_default(
            &fixture->adapter
        ) != ESP_OK) {
        return false;
    }

    if (!sht31_sensor_adapter_get_interface(
            &fixture->adapter,
            &fixture->sensor_interface
        )) {
        (void)sht31_sensor_adapter_deinit(&fixture->adapter);
        return false;
    }

    /*
     * Start the simulated relay ON to verify that controller
     * initialization explicitly requests a safe OFF state.
     */
    fixture->relay.relay_state = true;

    fixture->relay_interface.context = &fixture->relay;
    fixture->relay_interface.write_relay = integration_relay_write;

    const thermostat_config_t config = {
        .target_temperature_c = 24.0f,
        .differential_c = 1.0f
    };

    return thermostat_controller_init(
        &fixture->controller,
        &config,
        THERMOSTAT_MODE_AUTO,
        &fixture->sensor_interface,
        &fixture->relay_interface
    );
}


static void check_transition(
    integration_fixture_t *fixture,
    thermostat_sensor_status_t previous,
    thermostat_sensor_status_t current
)
{
    thermostat_sensor_status_event_t event = {0};

    CHECK(
        thermostat_controller_take_sensor_status_event(
            &fixture->controller,
            &event
        )
    );

    CHECK(event.previous_status == previous);
    CHECK(event.current_status == current);
}

static void test_startup_safe_output_and_automatic_control(void)
{
    integration_fixture_t fixture;

    CHECK(initialize_fixture(&fixture));

    CHECK(fixture.controller.initialized);
    CHECK(!fixture.relay.relay_state);
    CHECK(!fixture.controller.output.relay_on);
    CHECK(fixture.relay.write_calls == 1U);

    CHECK(
        thermostat_controller_get_sensor_status(&fixture.controller) ==
        THERMOSTAT_SENSOR_STATUS_INITIALIZING
    );

    /*
     * Raw temperature 30000 produces approximately 35.09 C.
     * This is above the 25 C automatic activation threshold.
     */
    publish_measurement(30000U, 32768U, false, false);

    CHECK(thermostat_controller_step(&fixture.controller));
    CHECK(fixture.relay.relay_state);
    CHECK(fixture.controller.output.relay_on);
    CHECK(
        thermostat_controller_is_communication_available(
            &fixture.controller
        )
    );

    CHECK(
        thermostat_controller_get_sensor_status(&fixture.controller) ==
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    const thermostat_environment_sample_t *environment =
        thermostat_controller_get_environment(&fixture.controller);

    CHECK(environment != NULL);

    if (environment != NULL) {
        CHECK(environment->temperature_valid);
        CHECK(environment->humidity_valid);
    }

    CHECK(
        thermostat_controller_get_status(&fixture.controller) ==
        THERMOSTAT_CONTROLLER_STATUS_OK
    );

    check_transition(
        &fixture,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    /*
     * Raw temperature 24000 produces approximately 19.12 C.
     * This is below the 23 C deactivation threshold.
     */
    publish_measurement(24000U, 32768U, false, false);

    CHECK(thermostat_controller_step(&fixture.controller));
    CHECK(!fixture.relay.relay_state);
    CHECK(!fixture.controller.output.relay_on);

    CHECK(
        thermostat_controller_get_sensor_status(&fixture.controller) ==
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    CHECK(
        sht31_sensor_adapter_deinit(&fixture.adapter) == ESP_OK
    );
}

static void test_temperature_crc_error_forces_safe_output_and_recovers(void)
{
    integration_fixture_t fixture;

    CHECK(initialize_fixture(&fixture));

    publish_measurement(30000U, 32768U, false, false);
    CHECK(thermostat_controller_step(&fixture.controller));
    CHECK(fixture.relay.relay_state);

    check_transition(
        &fixture,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    /*
     * I2C succeeds, but temperature CRC is corrupted.
     * Humidity remains independently valid.
     */
    publish_measurement(30000U, 32768U, true, false);

    CHECK(thermostat_controller_step(&fixture.controller));
    CHECK(!fixture.relay.relay_state);
    CHECK(!fixture.controller.output.relay_on);

    CHECK(
        thermostat_controller_is_communication_available(
            &fixture.controller
        )
    );

    CHECK(
        thermostat_controller_get_sensor_status(&fixture.controller) ==
        THERMOSTAT_SENSOR_STATUS_ERROR
    );

    CHECK(
        thermostat_controller_get_sensor_error(&fixture.controller) ==
        THERMOSTAT_SENSOR_ERROR_TEMPERATURE_REPORTED_INVALID
    );

    CHECK(
        thermostat_controller_get_status(&fixture.controller) ==
        THERMOSTAT_CONTROLLER_STATUS_SENSOR_DATA_INVALID
    );

    const thermostat_environment_sample_t *environment =
        thermostat_controller_get_environment(&fixture.controller);

    CHECK(environment != NULL);

    if (environment != NULL) {
        CHECK(!environment->temperature_valid);
        CHECK(environment->humidity_valid);
        CHECK(environment->temperature_c == 0.0f);
    }

    check_transition(
        &fixture,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        THERMOSTAT_SENSOR_STATUS_ERROR
    );

    /*
     * A new valid measurement recovers the sensor.
     * AUTO mode can resume temperature control.
     */
    publish_measurement(30000U, 32768U, false, false);

    CHECK(thermostat_controller_step(&fixture.controller));
    CHECK(fixture.relay.relay_state);
    CHECK(fixture.controller.output.relay_on);

    CHECK(
        thermostat_controller_get_sensor_status(&fixture.controller) ==
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    CHECK(
        thermostat_controller_get_sensor_error(&fixture.controller) ==
        THERMOSTAT_SENSOR_ERROR_NONE
    );

    check_transition(
        &fixture,
        THERMOSTAT_SENSOR_STATUS_ERROR,
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    CHECK(
        sht31_sensor_adapter_deinit(&fixture.adapter) == ESP_OK
    );
}

static void test_humidity_crc_error_does_not_interrupt_temperature_control(void)
{
    integration_fixture_t fixture;

    CHECK(initialize_fixture(&fixture));

    /*
     * The temperature is valid and high enough to activate the relay.
     * Only the humidity CRC is corrupted.
     */
    publish_measurement(30000U, 32768U, false, true);

    CHECK(thermostat_controller_step(&fixture.controller));

    CHECK(fixture.relay.relay_state);
    CHECK(fixture.controller.output.relay_on);

    CHECK(
        thermostat_controller_get_sensor_status(&fixture.controller) ==
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    CHECK(
        thermostat_controller_get_sensor_error(&fixture.controller) ==
        THERMOSTAT_SENSOR_ERROR_HUMIDITY_REPORTED_INVALID
    );

    CHECK(
        thermostat_controller_get_status(&fixture.controller) ==
        THERMOSTAT_CONTROLLER_STATUS_HUMIDITY_DATA_INVALID
    );

    const thermostat_environment_sample_t *environment =
        thermostat_controller_get_environment(&fixture.controller);

    CHECK(environment != NULL);

    if (environment != NULL) {
        CHECK(environment->temperature_valid);
        CHECK(!environment->humidity_valid);
        CHECK(environment->temperature_c > 25.0f);
    }

    check_transition(
        &fixture,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    /*
     * Restoring the humidity CRC does not create a new sensor-status
     * transition because the sensor remained ONLINE.
     */
    publish_measurement(30000U, 32768U, false, false);

    CHECK(thermostat_controller_step(&fixture.controller));
    CHECK(fixture.relay.relay_state);

    CHECK(
        thermostat_controller_get_status(&fixture.controller) ==
        THERMOSTAT_CONTROLLER_STATUS_OK
    );

    environment = thermostat_controller_get_environment(&fixture.controller);

    CHECK(environment != NULL);

    if (environment != NULL) {
        CHECK(environment->temperature_valid);
        CHECK(environment->humidity_valid);
    }

    thermostat_sensor_status_event_t event;

    CHECK(
        !thermostat_controller_take_sensor_status_event(
            &fixture.controller,
            &event
        )
    );

    CHECK(
        sht31_sensor_adapter_deinit(&fixture.adapter) == ESP_OK
    );
}

static void test_transport_failure_forces_offline_and_recovers(void)
{
    integration_fixture_t fixture;

    CHECK(initialize_fixture(&fixture));

    publish_measurement(30000U, 32768U, false, false);

    CHECK(thermostat_controller_step(&fixture.controller));
    CHECK(fixture.relay.relay_state);

    check_transition(
        &fixture,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    /*
     * Simulate a failed I2C command transmission.
     */
    mock_i2c_state.transmit_result = ESP_FAIL;

    CHECK(thermostat_controller_step(&fixture.controller));

    CHECK(!fixture.relay.relay_state);
    CHECK(!fixture.controller.output.relay_on);

    CHECK(
        !thermostat_controller_is_communication_available(
            &fixture.controller
        )
    );

    CHECK(
        thermostat_controller_get_sensor_status(&fixture.controller) ==
        THERMOSTAT_SENSOR_STATUS_OFFLINE
    );

    CHECK(
        thermostat_controller_get_sensor_error(&fixture.controller) ==
        THERMOSTAT_SENSOR_ERROR_COMMUNICATION
    );

    CHECK(
        thermostat_controller_get_status(&fixture.controller) ==
        THERMOSTAT_CONTROLLER_STATUS_SENSOR_READ_FAILED
    );

    const thermostat_environment_sample_t *environment =
        thermostat_controller_get_environment(&fixture.controller);

    CHECK(environment != NULL);

    if (environment != NULL) {
        CHECK(!environment->temperature_valid);
        CHECK(!environment->humidity_valid);
        CHECK(environment->temperature_c == 0.0f);
        CHECK(environment->relative_humidity_percent == 0.0f);
    }

    check_transition(
        &fixture,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        THERMOSTAT_SENSOR_STATUS_OFFLINE
    );

    /*
     * Restore communication and publish a valid measurement.
     */
    mock_i2c_state.transmit_result = ESP_OK;

    publish_measurement(30000U, 32768U, false, false);

    CHECK(thermostat_controller_step(&fixture.controller));
    CHECK(fixture.relay.relay_state);
    CHECK(fixture.controller.output.relay_on);

    CHECK(
        thermostat_controller_get_sensor_status(&fixture.controller) ==
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    CHECK(
        thermostat_controller_get_sensor_error(&fixture.controller) ==
        THERMOSTAT_SENSOR_ERROR_NONE
    );

    check_transition(
        &fixture,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        THERMOSTAT_SENSOR_STATUS_ONLINE
    );

    CHECK(
        sht31_sensor_adapter_deinit(&fixture.adapter) == ESP_OK
    );
}

static void test_both_crc_errors_force_safe_output(void)
{
    integration_fixture_t fixture;

    CHECK(initialize_fixture(&fixture));

    publish_measurement(30000U, 32768U, false, false);

    CHECK(thermostat_controller_step(&fixture.controller));
    CHECK(fixture.relay.relay_state);

    publish_measurement(30000U, 32768U, true, true);

    CHECK(thermostat_controller_step(&fixture.controller));

    CHECK(!fixture.relay.relay_state);
    CHECK(!fixture.controller.output.relay_on);

    CHECK(
        thermostat_controller_is_communication_available(
            &fixture.controller
        )
    );

    CHECK(
        thermostat_controller_get_sensor_status(&fixture.controller) ==
        THERMOSTAT_SENSOR_STATUS_ERROR
    );

    const thermostat_environment_sample_t *environment =
        thermostat_controller_get_environment(&fixture.controller);

    CHECK(environment != NULL);

    if (environment != NULL) {
        CHECK(!environment->temperature_valid);
        CHECK(!environment->humidity_valid);
    }

    CHECK(
        thermostat_controller_get_status(&fixture.controller) ==
        THERMOSTAT_CONTROLLER_STATUS_SENSOR_DATA_INVALID
    );

    CHECK(
        sht31_sensor_adapter_deinit(&fixture.adapter) == ESP_OK
    );
}

int main(void)
{
    test_startup_safe_output_and_automatic_control();
    test_temperature_crc_error_forces_safe_output_and_recovers();
    test_humidity_crc_error_does_not_interrupt_temperature_control();
    test_transport_failure_forces_offline_and_recovers();
    test_both_crc_errors_force_safe_output();

    printf(
        "\nSHT31 Controller Integration: %u checks, %u failures\n",
        tests_run,
        tests_failed
    );

    return tests_failed == 0U ? EXIT_SUCCESS : EXIT_FAILURE;
}
