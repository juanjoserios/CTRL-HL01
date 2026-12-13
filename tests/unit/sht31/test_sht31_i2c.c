#include "sht31_i2c.h"
#include "mock_i2c_master.h"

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

static esp_err_t initialize_default_sensor(sht31_i2c_t *sensor)
{
    sht31_i2c_config_t config;
    sht31_i2c_get_default_config(&config);

    return sht31_i2c_init(sensor, &config);
}

static void test_default_configuration(void)
{
    sht31_i2c_config_t config = {0};

    sht31_i2c_get_default_config(&config);

    CHECK(config.i2c_port == I2C_NUM_0);
    CHECK(config.sda_gpio == GPIO_NUM_8);
    CHECK(config.scl_gpio == GPIO_NUM_9);
    CHECK(config.frequency_hz == 100000U);
    CHECK(config.device_address == 0x44U);
    CHECK(!config.enable_internal_pullup);
}

static void test_successful_initialization(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);

    CHECK(sensor.initialized);
    CHECK(sensor.bus_handle != NULL);
    CHECK(sensor.device_handle != NULL);
    CHECK(sensor.device_address == 0x44U);

    CHECK(mock_i2c_state.new_bus_calls == 1U);
    CHECK(mock_i2c_state.add_device_calls == 1U);
    CHECK(mock_i2c_state.bus_created);
    CHECK(mock_i2c_state.device_created);

    CHECK(mock_i2c_state.last_bus_config.i2c_port == I2C_NUM_0);
    CHECK(mock_i2c_state.last_bus_config.sda_io_num == GPIO_NUM_8);
    CHECK(mock_i2c_state.last_bus_config.scl_io_num == GPIO_NUM_9);
    CHECK(
        mock_i2c_state.last_bus_config.flags.enable_internal_pullup == 0U
    );

    CHECK(
        mock_i2c_state.last_device_config.device_address == 0x44U
    );
    CHECK(
        mock_i2c_state.last_device_config.scl_speed_hz == 100000U
    );
    CHECK(
        mock_i2c_state.last_device_config.dev_addr_length ==
        I2C_ADDR_BIT_LEN_7
    );

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

static void test_custom_configuration(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};
    sht31_i2c_config_t config;

    sht31_i2c_get_default_config(&config);
    config.sda_gpio = 18;
    config.scl_gpio = 19;
    config.device_address = 0x45U;
    config.frequency_hz = 400000U;
    config.enable_internal_pullup = true;

    CHECK(sht31_i2c_init(&sensor, &config) == ESP_OK);

    CHECK(sensor.device_address == 0x45U);
    CHECK(mock_i2c_state.last_bus_config.sda_io_num == 18);
    CHECK(mock_i2c_state.last_bus_config.scl_io_num == 19);
    CHECK(
        mock_i2c_state.last_bus_config.flags.enable_internal_pullup == 1U
    );
    CHECK(
        mock_i2c_state.last_device_config.device_address == 0x45U
    );
    CHECK(
        mock_i2c_state.last_device_config.scl_speed_hz == 400000U
    );

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

static void test_initialization_invalid_arguments(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};
    sht31_i2c_config_t config;

    sht31_i2c_get_default_config(&config);

    CHECK(
        sht31_i2c_init(NULL, &config) == ESP_ERR_INVALID_ARG
    );

    CHECK(
        sht31_i2c_init(&sensor, NULL) == ESP_ERR_INVALID_ARG
    );

    config.scl_gpio = config.sda_gpio;
    CHECK(
        sht31_i2c_init(&sensor, &config) == ESP_ERR_INVALID_ARG
    );

    sht31_i2c_get_default_config(&config);
    config.frequency_hz = 0U;
    CHECK(
        sht31_i2c_init(&sensor, &config) == ESP_ERR_INVALID_ARG
    );

    sht31_i2c_get_default_config(&config);
    config.device_address = 0x80U;
    CHECK(
        sht31_i2c_init(&sensor, &config) == ESP_ERR_INVALID_ARG
    );

    CHECK(mock_i2c_state.new_bus_calls == 0U);
    CHECK(mock_i2c_state.add_device_calls == 0U);
}

static void test_bus_creation_failure(void)
{
    mock_i2c_reset();

    mock_i2c_state.new_bus_result = ESP_FAIL;

    sht31_i2c_t sensor = {0};

    CHECK(
        initialize_default_sensor(&sensor) == ESP_FAIL
    );

    CHECK(!sensor.initialized);
    CHECK(sensor.bus_handle == NULL);
    CHECK(sensor.device_handle == NULL);
    CHECK(mock_i2c_state.new_bus_calls == 1U);
    CHECK(mock_i2c_state.add_device_calls == 0U);
}

static void test_device_registration_failure_releases_bus(void)
{
    mock_i2c_reset();

    mock_i2c_state.add_device_result = ESP_FAIL;

    sht31_i2c_t sensor = {0};

    CHECK(
        initialize_default_sensor(&sensor) == ESP_FAIL
    );

    CHECK(!sensor.initialized);
    CHECK(sensor.bus_handle == NULL);
    CHECK(sensor.device_handle == NULL);

    CHECK(mock_i2c_state.new_bus_calls == 1U);
    CHECK(mock_i2c_state.add_device_calls == 1U);
    CHECK(mock_i2c_state.delete_bus_calls == 1U);
    CHECK(!mock_i2c_state.bus_created);
}

static void test_probe_success_and_failure(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);

    CHECK(sht31_i2c_probe(&sensor) == ESP_OK);
    CHECK(mock_i2c_state.probe_calls == 1U);
    CHECK(mock_i2c_state.last_probe_address == 0x44U);
    CHECK(mock_i2c_state.last_probe_timeout_ms == 100);

    mock_i2c_state.probe_result = ESP_ERR_NOT_FOUND;

    CHECK(
        sht31_i2c_probe(&sensor) == ESP_ERR_NOT_FOUND
    );
    CHECK(mock_i2c_state.probe_calls == 2U);

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

static void test_probe_invalid_state(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};

    CHECK(
        sht31_i2c_probe(&sensor) == ESP_ERR_INVALID_STATE
    );

    CHECK(mock_i2c_state.probe_calls == 0U);
}

static void test_successful_measurement(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};
    uint8_t frame[6];

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);

    create_frame(32768U, 32768U, frame);
    mock_i2c_set_receive_data(frame, sizeof(frame));

    sht31_measurement_t measurement = {0};
    sht31_protocol_status_t protocol_status =
        SHT31_PROTOCOL_INVALID_ARGUMENT;

    CHECK(
        sht31_i2c_read_measurement(
            &sensor,
            &measurement,
            &protocol_status
        ) == ESP_OK
    );

    CHECK(protocol_status == SHT31_PROTOCOL_OK);
    CHECK(measurement.temperature_valid);
    CHECK(measurement.humidity_valid);

    const float expected_temperature =
        -45.0f + (175.0f * 32768.0f / 65535.0f);

    const float expected_humidity =
        100.0f * 32768.0f / 65535.0f;

    CHECK(
        fabsf(measurement.temperature_c - expected_temperature) < 0.001f
    );
    CHECK(
        fabsf(
            measurement.relative_humidity_percent - expected_humidity
        ) < 0.001f
    );

    CHECK(mock_i2c_state.transmit_calls == 1U);
    CHECK(mock_i2c_state.last_tx_size == 2U);
    CHECK(mock_i2c_state.last_tx_data[0] == 0x24U);
    CHECK(mock_i2c_state.last_tx_data[1] == 0x00U);
    CHECK(mock_i2c_state.last_tx_timeout_ms == 100);

    CHECK(mock_i2c_state.delay_calls == 1U);
    CHECK(mock_i2c_state.last_delay_ticks == 20U);

    CHECK(mock_i2c_state.receive_calls == 1U);
    CHECK(mock_i2c_state.last_rx_size == 6U);
    CHECK(mock_i2c_state.last_rx_timeout_ms == 100);

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

static void test_temperature_crc_error_keeps_humidity(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};
    uint8_t frame[6];

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);

    create_frame(32768U, 32768U, frame);
    frame[2] ^= 0x01U;
    mock_i2c_set_receive_data(frame, sizeof(frame));

    sht31_measurement_t measurement = {0};
    sht31_protocol_status_t protocol_status;

    CHECK(
        sht31_i2c_read_measurement(
            &sensor,
            &measurement,
            &protocol_status
        ) == ESP_OK
    );

    CHECK(
        protocol_status == SHT31_PROTOCOL_TEMPERATURE_CRC_ERROR
    );
    CHECK(!measurement.temperature_valid);
    CHECK(measurement.humidity_valid);
    CHECK(measurement.temperature_c == 0.0f);
    CHECK(
        fabsf(
            measurement.relative_humidity_percent -
            (100.0f * 32768.0f / 65535.0f)
        ) < 0.001f
    );

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

static void test_humidity_crc_error_keeps_temperature(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};
    uint8_t frame[6];

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);

    create_frame(32768U, 32768U, frame);
    frame[5] ^= 0x01U;
    mock_i2c_set_receive_data(frame, sizeof(frame));

    sht31_measurement_t measurement = {0};
    sht31_protocol_status_t protocol_status;

    CHECK(
        sht31_i2c_read_measurement(
            &sensor,
            &measurement,
            &protocol_status
        ) == ESP_OK
    );

    CHECK(
        protocol_status == SHT31_PROTOCOL_HUMIDITY_CRC_ERROR
    );
    CHECK(measurement.temperature_valid);
    CHECK(!measurement.humidity_valid);
    CHECK(
        fabsf(
            measurement.temperature_c -
            (-45.0f + (175.0f * 32768.0f / 65535.0f))
        ) < 0.001f
    );
    CHECK(measurement.relative_humidity_percent == 0.0f);

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

static void test_both_crc_errors(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};
    uint8_t frame[6];

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);

    create_frame(32768U, 32768U, frame);
    frame[2] ^= 0x01U;
    frame[5] ^= 0x01U;
    mock_i2c_set_receive_data(frame, sizeof(frame));

    sht31_measurement_t measurement = {0};
    sht31_protocol_status_t protocol_status;

    CHECK(
        sht31_i2c_read_measurement(
            &sensor,
            &measurement,
            &protocol_status
        ) == ESP_OK
    );

    CHECK(
        protocol_status == SHT31_PROTOCOL_BOTH_CRC_ERROR
    );
    CHECK(!measurement.temperature_valid);
    CHECK(!measurement.humidity_valid);

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

static void test_transmit_failure_stops_measurement(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);

    mock_i2c_state.transmit_result = ESP_FAIL;

    sht31_measurement_t measurement = {
        .temperature_c = 99.0f,
        .relative_humidity_percent = 88.0f,
        .temperature_valid = true,
        .humidity_valid = true
    };

    sht31_protocol_status_t protocol_status = SHT31_PROTOCOL_OK;

    CHECK(
        sht31_i2c_read_measurement(
            &sensor,
            &measurement,
            &protocol_status
        ) == ESP_FAIL
    );

    CHECK(!measurement.temperature_valid);
    CHECK(!measurement.humidity_valid);
    CHECK(measurement.temperature_c == 0.0f);
    CHECK(measurement.relative_humidity_percent == 0.0f);

    CHECK(mock_i2c_state.transmit_calls == 1U);
    CHECK(mock_i2c_state.delay_calls == 0U);
    CHECK(mock_i2c_state.receive_calls == 0U);

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

static void test_receive_failure_is_reported(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);

    mock_i2c_state.receive_result = ESP_FAIL;

    sht31_measurement_t measurement = {
        .temperature_c = 99.0f,
        .relative_humidity_percent = 88.0f,
        .temperature_valid = true,
        .humidity_valid = true
    };

    sht31_protocol_status_t protocol_status = SHT31_PROTOCOL_OK;

    CHECK(
        sht31_i2c_read_measurement(
            &sensor,
            &measurement,
            &protocol_status
        ) == ESP_FAIL
    );

    CHECK(mock_i2c_state.transmit_calls == 1U);
    CHECK(mock_i2c_state.delay_calls == 1U);
    CHECK(mock_i2c_state.receive_calls == 1U);

    CHECK(!measurement.temperature_valid);
    CHECK(!measurement.humidity_valid);
    CHECK(measurement.temperature_c == 0.0f);
    CHECK(measurement.relative_humidity_percent == 0.0f);

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

static void test_read_invalid_arguments_and_state(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};
    sht31_measurement_t measurement = {0};
    sht31_protocol_status_t protocol_status;

    CHECK(
        sht31_i2c_read_measurement(
            NULL,
            &measurement,
            &protocol_status
        ) == ESP_ERR_INVALID_ARG
    );

    CHECK(
        sht31_i2c_read_measurement(
            &sensor,
            NULL,
            &protocol_status
        ) == ESP_ERR_INVALID_ARG
    );

    CHECK(
        sht31_i2c_read_measurement(
            &sensor,
            &measurement,
            NULL
        ) == ESP_ERR_INVALID_ARG
    );

    CHECK(
        sht31_i2c_read_measurement(
            &sensor,
            &measurement,
            &protocol_status
        ) == ESP_ERR_INVALID_STATE
    );

    CHECK(mock_i2c_state.transmit_calls == 0U);
    CHECK(mock_i2c_state.receive_calls == 0U);
}

static void test_deinitialization(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);
    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);

    CHECK(!sensor.initialized);
    CHECK(sensor.bus_handle == NULL);
    CHECK(sensor.device_handle == NULL);
    CHECK(sensor.device_address == 0U);

    CHECK(mock_i2c_state.remove_device_calls == 1U);
    CHECK(mock_i2c_state.delete_bus_calls == 1U);
    CHECK(!mock_i2c_state.device_created);
    CHECK(!mock_i2c_state.bus_created);

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
    CHECK(sht31_i2c_deinit(NULL) == ESP_ERR_INVALID_ARG);
}

static void test_deinitialization_device_removal_failure(void)
{
    mock_i2c_reset();

    sht31_i2c_t sensor = {0};

    CHECK(initialize_default_sensor(&sensor) == ESP_OK);

    mock_i2c_state.remove_device_result = ESP_FAIL;

    CHECK(sht31_i2c_deinit(&sensor) == ESP_FAIL);

    CHECK(sensor.initialized);
    CHECK(sensor.device_handle != NULL);
    CHECK(sensor.bus_handle != NULL);
    CHECK(mock_i2c_state.delete_bus_calls == 0U);

    mock_i2c_state.remove_device_result = ESP_OK;

    CHECK(sht31_i2c_deinit(&sensor) == ESP_OK);
}

int main(void)
{
    test_default_configuration();
    test_successful_initialization();
    test_custom_configuration();
    test_initialization_invalid_arguments();
    test_bus_creation_failure();
    test_device_registration_failure_releases_bus();
    test_probe_success_and_failure();
    test_probe_invalid_state();
    test_successful_measurement();
    test_temperature_crc_error_keeps_humidity();
    test_humidity_crc_error_keeps_temperature();
    test_both_crc_errors();
    test_transmit_failure_stops_measurement();
    test_receive_failure_is_reported();
    test_read_invalid_arguments_and_state();
    test_deinitialization();
    test_deinitialization_device_removal_failure();

    printf(
        "\nSHT31 I2C Driver: %u checks, %u failures\n",
        tests_run,
        tests_failed
    );

    return tests_failed == 0U ? EXIT_SUCCESS : EXIT_FAILURE;
}
