#include "sht31_i2c.h"

#include <stddef.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SHT31_COMMAND_HIGH_REPEATABILITY_NO_STRETCH_MSB 0x24U
#define SHT31_COMMAND_HIGH_REPEATABILITY_NO_STRETCH_LSB 0x00U

#define SHT31_FRAME_LENGTH 6U
#define SHT31_I2C_GLITCH_IGNORE_COUNT 7U

void sht31_i2c_get_default_config(
    sht31_i2c_config_t *config
)
{
    if (config == NULL) {
        return;
    }

    *config = (sht31_i2c_config_t) {
        .i2c_port = I2C_NUM_0,
        .sda_gpio = SHT31_I2C_DEFAULT_SDA_GPIO,
        .scl_gpio = SHT31_I2C_DEFAULT_SCL_GPIO,
        .frequency_hz = SHT31_I2C_DEFAULT_FREQUENCY_HZ,
        .device_address = SHT31_I2C_DEFAULT_ADDRESS,
        .enable_internal_pullup = false
    };
}

esp_err_t sht31_i2c_init(
    sht31_i2c_t *sensor,
    const sht31_i2c_config_t *config
)
{
    if (sensor == NULL || config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (config->sda_gpio == config->scl_gpio ||
        config->frequency_hz == 0U ||
        config->device_address > 0x7FU) {
        return ESP_ERR_INVALID_ARG;
    }

    /*
     * The caller must zero-initialize this structure before
     * the first initialization and deinitialize before reusing it.
     */
    *sensor = (sht31_i2c_t) {0};

    const i2c_master_bus_config_t bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = config->i2c_port,
        .sda_io_num = config->sda_gpio,
        .scl_io_num = config->scl_gpio,
        .glitch_ignore_cnt = SHT31_I2C_GLITCH_IGNORE_COUNT,
        .flags.enable_internal_pullup =
            config->enable_internal_pullup
    };

    esp_err_t result = i2c_new_master_bus(
        &bus_config,
        &sensor->bus_handle
    );

    if (result != ESP_OK) {
        memset(sensor, 0, sizeof(*sensor));
        return result;
    }

    const i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = config->device_address,
        .scl_speed_hz = config->frequency_hz
    };

    result = i2c_master_bus_add_device(
        sensor->bus_handle,
        &device_config,
        &sensor->device_handle
    );

    if (result != ESP_OK) {
        (void)i2c_del_master_bus(sensor->bus_handle);
        memset(sensor, 0, sizeof(*sensor));
        return result;
    }

    sensor->device_address = config->device_address;
    sensor->initialized = true;

    return ESP_OK;
}

esp_err_t sht31_i2c_probe(
    sht31_i2c_t *sensor
)
{
    if (sensor == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!sensor->initialized || sensor->bus_handle == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    return i2c_master_probe(
        sensor->bus_handle,
        sensor->device_address,
        SHT31_I2C_TRANSFER_TIMEOUT_MS
    );
}

esp_err_t sht31_i2c_read_measurement(
    sht31_i2c_t *sensor,
    sht31_measurement_t *measurement,
    sht31_protocol_status_t *protocol_status
)
{
    if (sensor == NULL ||
        measurement == NULL ||
        protocol_status == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    *measurement = (sht31_measurement_t) {0};
    *protocol_status = SHT31_PROTOCOL_INVALID_ARGUMENT;

    if (!sensor->initialized || sensor->device_handle == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    const uint8_t command[2] = {
        SHT31_COMMAND_HIGH_REPEATABILITY_NO_STRETCH_MSB,
        SHT31_COMMAND_HIGH_REPEATABILITY_NO_STRETCH_LSB
    };

    esp_err_t result = i2c_master_transmit(
        sensor->device_handle,
        command,
        sizeof(command),
        SHT31_I2C_TRANSFER_TIMEOUT_MS
    );

    if (result != ESP_OK) {
        return result;
    }

    /*
     * High-repeatability conversion takes up to 15.5 ms.
     * Wait 20 ms before requesting the measurement frame.
     */
    TickType_t delay_ticks =
        pdMS_TO_TICKS(SHT31_I2C_MEASUREMENT_WAIT_MS);

    if (delay_ticks == 0U) {
        delay_ticks = 1U;
    }

    vTaskDelay(delay_ticks);

    uint8_t frame[SHT31_FRAME_LENGTH] = {0};

    result = i2c_master_receive(
        sensor->device_handle,
        frame,
        sizeof(frame),
        SHT31_I2C_TRANSFER_TIMEOUT_MS
    );

    if (result != ESP_OK) {
        return result;
    }

    /*
     * A successful I2C transfer remains successful even when
     * one or both CRC checks fail. The protocol decoder reports
     * independent validity flags for temperature and humidity.
     */
    *protocol_status = sht31_decode_measurement(
        frame,
        measurement
    );

    if (*protocol_status == SHT31_PROTOCOL_INVALID_ARGUMENT) {
        return ESP_ERR_INVALID_ARG;
    }

    return ESP_OK;
}

esp_err_t sht31_i2c_deinit(
    sht31_i2c_t *sensor
)
{
    if (sensor == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (sensor->device_handle != NULL) {
        esp_err_t result = i2c_master_bus_rm_device(
            sensor->device_handle
        );

        if (result != ESP_OK) {
            return result;
        }

        sensor->device_handle = NULL;
    }

    if (sensor->bus_handle != NULL) {
        esp_err_t result = i2c_del_master_bus(
            sensor->bus_handle
        );

        if (result != ESP_OK) {
            return result;
        }

        sensor->bus_handle = NULL;
    }

    sensor->device_address = 0U;
    sensor->initialized = false;

    return ESP_OK;
}
