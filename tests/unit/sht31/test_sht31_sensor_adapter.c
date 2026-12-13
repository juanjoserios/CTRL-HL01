#include "sht31_sensor_adapter.h"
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

static void initialize_sample(
    thermostat_environment_sample_t *sample
)
{
    *sample = (thermostat_environment_sample_t) {
        .temperature_c = 99.0f,
        .relative_humidity_percent = 88.0f,
        .temperature_valid = true,
        .humidity_valid = true
    };
}

static void test_default_initialization_and_interface(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    thermostat_sensor_interface_t interface = {0};

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_OK
    );

    CHECK(adapter.initialized);
    CHECK(adapter.sht31.initialized);
    CHECK(adapter.sht31.device_address == 0x44U);

    CHECK(
        mock_i2c_state.last_bus_config.sda_io_num == GPIO_NUM_8
    );
    CHECK(
        mock_i2c_state.last_bus_config.scl_io_num == GPIO_NUM_9
    );
    CHECK(
        mock_i2c_state.last_device_config.scl_speed_hz == 100000U
    );

    CHECK(
        sht31_sensor_adapter_get_interface(
            &adapter,
            &interface
        )
    );

    CHECK(interface.context == &adapter);
    CHECK(
        interface.read_environment ==
        sht31_sensor_adapter_read_environment
    );

    CHECK(sht31_sensor_adapter_probe(&adapter) == ESP_OK);
    CHECK(mock_i2c_state.last_probe_address == 0x44U);

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) ==
        ESP_ERR_INVALID_STATE
    );
    CHECK(mock_i2c_state.new_bus_calls == 1U);

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
    CHECK(!adapter.initialized);
}

static void test_custom_configuration(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    sht31_i2c_config_t config;

    sht31_i2c_get_default_config(&config);
    config.sda_gpio = 18;
    config.scl_gpio = 19;
    config.device_address = 0x45U;
    config.frequency_hz = 400000U;
    config.enable_internal_pullup = true;

    CHECK(
        sht31_sensor_adapter_init(&adapter, &config) == ESP_OK
    );

    CHECK(adapter.initialized);
    CHECK(adapter.sht31.device_address == 0x45U);
    CHECK(
        mock_i2c_state.last_bus_config.sda_io_num == 18
    );
    CHECK(
        mock_i2c_state.last_bus_config.scl_io_num == 19
    );
    CHECK(
        mock_i2c_state.last_bus_config.flags.enable_internal_pullup == 1U
    );

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_invalid_arguments_and_uninitialized_adapter(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    sht31_i2c_config_t config;
    thermostat_sensor_interface_t interface = {0};
    thermostat_environment_sample_t sample;

    sht31_i2c_get_default_config(&config);

    CHECK(
        sht31_sensor_adapter_init(NULL, &config) ==
        ESP_ERR_INVALID_ARG
    );
    CHECK(
        sht31_sensor_adapter_init(&adapter, NULL) ==
        ESP_ERR_INVALID_ARG
    );

    CHECK(
        !sht31_sensor_adapter_get_interface(NULL, &interface)
    );
    CHECK(
        !sht31_sensor_adapter_get_interface(&adapter, NULL)
    );

    CHECK(
        !sht31_sensor_adapter_get_interface(&adapter, &interface)
    );

    CHECK(
        sht31_sensor_adapter_probe(&adapter) ==
        ESP_ERR_INVALID_STATE
    );

    initialize_sample(&sample);

    CHECK(
        !sht31_sensor_adapter_read_environment(&adapter, &sample)
    );
    CHECK(!sample.temperature_valid);
    CHECK(!sample.humidity_valid);
    CHECK(sample.temperature_c == 0.0f);
    CHECK(sample.relative_humidity_percent == 0.0f);

    initialize_sample(&sample);

    CHECK(
        !sht31_sensor_adapter_read_environment(NULL, &sample)
    );
    CHECK(!sample.temperature_valid);
    CHECK(!sample.humidity_valid);
    CHECK(sample.temperature_c == 0.0f);
    CHECK(sample.relative_humidity_percent == 0.0f);

    CHECK(
        !sht31_sensor_adapter_read_environment(&adapter, NULL)
    );

    CHECK(
        sht31_sensor_adapter_read_environment(NULL, NULL) == false
    );

    CHECK(sht31_sensor_adapter_deinit(NULL) == ESP_ERR_INVALID_ARG);
    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_bus_initialization_failure(void)
{
    mock_i2c_reset();

    mock_i2c_state.new_bus_result = ESP_FAIL;

    sht31_sensor_adapter_t adapter = {0};
    thermostat_environment_sample_t sample;

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_FAIL
    );

    CHECK(!adapter.initialized);

    initialize_sample(&sample);

    CHECK(
        !sht31_sensor_adapter_read_environment(&adapter, &sample)
    );

    CHECK(!sample.temperature_valid);
    CHECK(!sample.humidity_valid);
    CHECK(sample.temperature_c == 0.0f);
    CHECK(sample.relative_humidity_percent == 0.0f);

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_device_registration_failure(void)
{
    mock_i2c_reset();

    mock_i2c_state.add_device_result = ESP_FAIL;

    sht31_sensor_adapter_t adapter = {0};

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_FAIL
    );

    CHECK(!adapter.initialized);
    CHECK(mock_i2c_state.new_bus_calls == 1U);
    CHECK(mock_i2c_state.add_device_calls == 1U);
    CHECK(mock_i2c_state.delete_bus_calls == 1U);
    CHECK(!mock_i2c_state.bus_created);

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_valid_environment_callback(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    thermostat_sensor_interface_t interface = {0};
    thermostat_environment_sample_t sample;
    uint8_t frame[6];

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_OK
    );

    create_frame(32768U, 32768U, frame);
    mock_i2c_set_receive_data(frame, sizeof(frame));

    CHECK(
        sht31_sensor_adapter_get_interface(
            &adapter,
            &interface
        )
    );

    initialize_sample(&sample);

    CHECK(
        interface.read_environment(
            interface.context,
            &sample
        )
    );

    CHECK(sample.temperature_valid);
    CHECK(sample.humidity_valid);

    const float expected_temperature =
        -45.0f + (175.0f * 32768.0f / 65535.0f);

    const float expected_humidity =
        100.0f * 32768.0f / 65535.0f;

    CHECK(
        fabsf(sample.temperature_c - expected_temperature) < 0.001f
    );

    CHECK(
        fabsf(
            sample.relative_humidity_percent - expected_humidity
        ) < 0.001f
    );

    CHECK(mock_i2c_state.transmit_calls == 1U);
    CHECK(mock_i2c_state.receive_calls == 1U);
    CHECK(mock_i2c_state.delay_calls == 1U);

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_temperature_crc_error_preserves_humidity(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    thermostat_environment_sample_t sample;
    uint8_t frame[6];

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_OK
    );

    create_frame(32768U, 32768U, frame);
    frame[2] ^= 0x01U;

    mock_i2c_set_receive_data(frame, sizeof(frame));
    initialize_sample(&sample);

    CHECK(
        sht31_sensor_adapter_read_environment(
            &adapter,
            &sample
        )
    );

    CHECK(!sample.temperature_valid);
    CHECK(sample.humidity_valid);
    CHECK(sample.temperature_c == 0.0f);

    CHECK(
        fabsf(
            sample.relative_humidity_percent -
            (100.0f * 32768.0f / 65535.0f)
        ) < 0.001f
    );

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_humidity_crc_error_preserves_temperature(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    thermostat_environment_sample_t sample;
    uint8_t frame[6];

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_OK
    );

    create_frame(32768U, 32768U, frame);
    frame[5] ^= 0x01U;

    mock_i2c_set_receive_data(frame, sizeof(frame));
    initialize_sample(&sample);

    CHECK(
        sht31_sensor_adapter_read_environment(
            &adapter,
            &sample
        )
    );

    CHECK(sample.temperature_valid);
    CHECK(!sample.humidity_valid);
    CHECK(sample.relative_humidity_percent == 0.0f);

    CHECK(
        fabsf(
            sample.temperature_c -
            (-45.0f + (175.0f * 32768.0f / 65535.0f))
        ) < 0.001f
    );

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_both_crc_errors(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    thermostat_environment_sample_t sample;
    uint8_t frame[6];

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_OK
    );

    create_frame(32768U, 32768U, frame);
    frame[2] ^= 0x01U;
    frame[5] ^= 0x01U;

    mock_i2c_set_receive_data(frame, sizeof(frame));
    initialize_sample(&sample);

    CHECK(
        sht31_sensor_adapter_read_environment(
            &adapter,
            &sample
        )
    );

    CHECK(!sample.temperature_valid);
    CHECK(!sample.humidity_valid);
    CHECK(sample.temperature_c == 0.0f);
    CHECK(sample.relative_humidity_percent == 0.0f);

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_transmission_failure_returns_offline_sample(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    thermostat_environment_sample_t sample;

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_OK
    );

    mock_i2c_state.transmit_result = ESP_FAIL;
    initialize_sample(&sample);

    CHECK(
        !sht31_sensor_adapter_read_environment(
            &adapter,
            &sample
        )
    );

    CHECK(!sample.temperature_valid);
    CHECK(!sample.humidity_valid);
    CHECK(sample.temperature_c == 0.0f);
    CHECK(sample.relative_humidity_percent == 0.0f);

    CHECK(mock_i2c_state.transmit_calls == 1U);
    CHECK(mock_i2c_state.delay_calls == 0U);
    CHECK(mock_i2c_state.receive_calls == 0U);

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_receive_failure_returns_offline_sample(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    thermostat_environment_sample_t sample;

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_OK
    );

    mock_i2c_state.receive_result = ESP_FAIL;
    initialize_sample(&sample);

    CHECK(
        !sht31_sensor_adapter_read_environment(
            &adapter,
            &sample
        )
    );

    CHECK(!sample.temperature_valid);
    CHECK(!sample.humidity_valid);
    CHECK(sample.temperature_c == 0.0f);
    CHECK(sample.relative_humidity_percent == 0.0f);

    CHECK(mock_i2c_state.transmit_calls == 1U);
    CHECK(mock_i2c_state.delay_calls == 1U);
    CHECK(mock_i2c_state.receive_calls == 1U);

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

static void test_recovery_after_communication_failure(void)
{
    mock_i2c_reset();

    sht31_sensor_adapter_t adapter = {0};
    thermostat_environment_sample_t sample;
    uint8_t frame[6];

    CHECK(
        sht31_sensor_adapter_init_default(&adapter) == ESP_OK
    );

    mock_i2c_state.transmit_result = ESP_FAIL;
    initialize_sample(&sample);

    CHECK(
        !sht31_sensor_adapter_read_environment(
            &adapter,
            &sample
        )
    );
    CHECK(!sample.temperature_valid);
    CHECK(!sample.humidity_valid);

    mock_i2c_state.transmit_result = ESP_OK;

    create_frame(32768U, 32768U, frame);
    mock_i2c_set_receive_data(frame, sizeof(frame));

    CHECK(
        sht31_sensor_adapter_read_environment(
            &adapter,
            &sample
        )
    );

    CHECK(sample.temperature_valid);
    CHECK(sample.humidity_valid);

    CHECK(sht31_sensor_adapter_deinit(&adapter) == ESP_OK);
}

int main(void)
{
    test_default_initialization_and_interface();
    test_custom_configuration();
    test_invalid_arguments_and_uninitialized_adapter();
    test_bus_initialization_failure();
    test_device_registration_failure();
    test_valid_environment_callback();
    test_temperature_crc_error_preserves_humidity();
    test_humidity_crc_error_preserves_temperature();
    test_both_crc_errors();
    test_transmission_failure_returns_offline_sample();
    test_receive_failure_returns_offline_sample();
    test_recovery_after_communication_failure();

    printf(
        "\nSHT31 Sensor Adapter: %u checks, %u failures\n",
        tests_run,
        tests_failed
    );

    return tests_failed == 0U ? EXIT_SUCCESS : EXIT_FAILURE;
}
