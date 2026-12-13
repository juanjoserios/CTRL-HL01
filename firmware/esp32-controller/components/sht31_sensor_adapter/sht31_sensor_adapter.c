#include "sht31_sensor_adapter.h"

#include <string.h>

esp_err_t sht31_sensor_adapter_init(
    sht31_sensor_adapter_t *adapter,
    const sht31_i2c_config_t *config
)
{
    if (adapter == NULL || config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (adapter->initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    memset(adapter, 0, sizeof(*adapter));

    const esp_err_t result = sht31_i2c_init(
        &adapter->sht31,
        config
    );

    if (result != ESP_OK) {
        memset(adapter, 0, sizeof(*adapter));
        return result;
    }

    adapter->initialized = true;

    return ESP_OK;
}

esp_err_t sht31_sensor_adapter_init_default(
    sht31_sensor_adapter_t *adapter
)
{
    if (adapter == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    sht31_i2c_config_t config;

    sht31_i2c_get_default_config(&config);

    return sht31_sensor_adapter_init(adapter, &config);
}

esp_err_t sht31_sensor_adapter_probe(
    sht31_sensor_adapter_t *adapter
)
{
    if (adapter == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!adapter->initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    return sht31_i2c_probe(&adapter->sht31);
}

bool sht31_sensor_adapter_read_environment(
    void *context,
    thermostat_environment_sample_t *sample
)
{
    if (sample == NULL) {
        return false;
    }

    /*
     * Always initialize the output.
     * Failed communication must never expose stale measurements.
     */
    memset(sample, 0, sizeof(*sample));

    if (context == NULL) {
        return false;
    }

    sht31_sensor_adapter_t *adapter =
        (sht31_sensor_adapter_t *)context;

    if (!adapter->initialized) {
        return false;
    }

    sht31_measurement_t measurement = {0};

    sht31_protocol_status_t protocol_status =
        SHT31_PROTOCOL_INVALID_ARGUMENT;

    const esp_err_t result = sht31_i2c_read_measurement(
        &adapter->sht31,
        &measurement,
        &protocol_status
    );

    if (result != ESP_OK) {
        return false;
    }

    /*
     * The I2C transaction succeeded.
     * CRC validity remains independent for each measurement.
     */
    sample->temperature_c = measurement.temperature_c;
    sample->relative_humidity_percent =
        measurement.relative_humidity_percent;

    sample->temperature_valid = measurement.temperature_valid;
    sample->humidity_valid = measurement.humidity_valid;

    return true;
}

bool sht31_sensor_adapter_get_interface(
    sht31_sensor_adapter_t *adapter,
    thermostat_sensor_interface_t *sensor_interface
)
{
    if (adapter == NULL || sensor_interface == NULL) {
        return false;
    }

    if (!adapter->initialized) {
        return false;
    }

    sensor_interface->context = adapter;
    sensor_interface->read_environment =
        sht31_sensor_adapter_read_environment;

    return true;
}

esp_err_t sht31_sensor_adapter_deinit(
    sht31_sensor_adapter_t *adapter
)
{
    if (adapter == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!adapter->initialized) {
        return ESP_OK;
    }

    const esp_err_t result = sht31_i2c_deinit(
        &adapter->sht31
    );

    if (result != ESP_OK) {
        return result;
    }

    adapter->initialized = false;

    return ESP_OK;
}
