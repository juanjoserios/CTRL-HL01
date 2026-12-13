#include "mock_i2c_master.h"

#include <string.h>

struct i2c_master_bus_t {
    unsigned int marker;
};

struct i2c_master_dev_t {
    unsigned int marker;
};

static struct i2c_master_bus_t mock_bus;
static struct i2c_master_dev_t mock_device;

mock_i2c_state_t mock_i2c_state;

void mock_i2c_reset(void)
{
    memset(&mock_i2c_state, 0, sizeof(mock_i2c_state));
    memset(&mock_bus, 0, sizeof(mock_bus));
    memset(&mock_device, 0, sizeof(mock_device));
}

void mock_i2c_set_receive_data(
    const uint8_t *data,
    size_t length
)
{
    if (data == NULL || length > MOCK_I2C_MAX_RX_SIZE) {
        mock_i2c_state.rx_data_size = 0U;
        return;
    }

    memcpy(mock_i2c_state.rx_data, data, length);
    mock_i2c_state.rx_data_size = length;
}

esp_err_t i2c_new_master_bus(
    const i2c_master_bus_config_t *config,
    i2c_master_bus_handle_t *ret_handle
)
{
    mock_i2c_state.new_bus_calls++;

    if (ret_handle == NULL || config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    *ret_handle = NULL;
    mock_i2c_state.last_bus_config = *config;

    if (mock_i2c_state.new_bus_result != ESP_OK) {
        return mock_i2c_state.new_bus_result;
    }

    mock_bus.marker = 1U;
    mock_i2c_state.bus_created = true;
    *ret_handle = &mock_bus;

    return ESP_OK;
}

esp_err_t i2c_master_bus_add_device(
    i2c_master_bus_handle_t bus_handle,
    const i2c_device_config_t *config,
    i2c_master_dev_handle_t *ret_handle
)
{
    mock_i2c_state.add_device_calls++;

    if (bus_handle != &mock_bus ||
        config == NULL ||
        ret_handle == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    *ret_handle = NULL;
    mock_i2c_state.last_device_config = *config;

    if (mock_i2c_state.add_device_result != ESP_OK) {
        return mock_i2c_state.add_device_result;
    }

    mock_device.marker = 1U;
    mock_i2c_state.device_created = true;
    *ret_handle = &mock_device;

    return ESP_OK;
}

esp_err_t i2c_master_probe(
    i2c_master_bus_handle_t bus_handle,
    uint16_t address,
    int timeout_ms
)
{
    mock_i2c_state.probe_calls++;
    mock_i2c_state.last_probe_address = address;
    mock_i2c_state.last_probe_timeout_ms = timeout_ms;

    if (bus_handle != &mock_bus || !mock_i2c_state.bus_created) {
        return ESP_ERR_INVALID_STATE;
    }

    return mock_i2c_state.probe_result;
}

esp_err_t i2c_master_transmit(
    i2c_master_dev_handle_t device_handle,
    const uint8_t *data,
    size_t data_size,
    int timeout_ms
)
{
    mock_i2c_state.transmit_calls++;
    mock_i2c_state.last_tx_size = data_size;
    mock_i2c_state.last_tx_timeout_ms = timeout_ms;

    if (device_handle != &mock_device ||
        !mock_i2c_state.device_created ||
        (data == NULL && data_size != 0U) ||
        data_size > MOCK_I2C_MAX_TX_SIZE) {
        return ESP_ERR_INVALID_ARG;
    }

    if (data_size > 0U) {
        memcpy(mock_i2c_state.last_tx_data, data, data_size);
    }

    return mock_i2c_state.transmit_result;
}

esp_err_t i2c_master_receive(
    i2c_master_dev_handle_t device_handle,
    uint8_t *data,
    size_t data_size,
    int timeout_ms
)
{
    mock_i2c_state.receive_calls++;
    mock_i2c_state.last_rx_size = data_size;
    mock_i2c_state.last_rx_timeout_ms = timeout_ms;

    if (device_handle != &mock_device ||
        !mock_i2c_state.device_created ||
        data == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (mock_i2c_state.receive_result != ESP_OK) {
        return mock_i2c_state.receive_result;
    }

    if (data_size != mock_i2c_state.rx_data_size) {
        return ESP_ERR_INVALID_ARG;
    }

    memcpy(data, mock_i2c_state.rx_data, data_size);

    return ESP_OK;
}

esp_err_t i2c_master_bus_rm_device(
    i2c_master_dev_handle_t device_handle
)
{
    mock_i2c_state.remove_device_calls++;

    if (device_handle != &mock_device ||
        !mock_i2c_state.device_created) {
        return ESP_ERR_INVALID_STATE;
    }

    if (mock_i2c_state.remove_device_result != ESP_OK) {
        return mock_i2c_state.remove_device_result;
    }

    mock_i2c_state.device_created = false;
    mock_device.marker = 0U;

    return ESP_OK;
}

esp_err_t i2c_del_master_bus(
    i2c_master_bus_handle_t bus_handle
)
{
    mock_i2c_state.delete_bus_calls++;

    if (bus_handle != &mock_bus ||
        !mock_i2c_state.bus_created) {
        return ESP_ERR_INVALID_STATE;
    }

    if (mock_i2c_state.delete_bus_result != ESP_OK) {
        return mock_i2c_state.delete_bus_result;
    }

    mock_i2c_state.bus_created = false;
    mock_bus.marker = 0U;

    return ESP_OK;
}

void vTaskDelay(TickType_t ticks)
{
    mock_i2c_state.delay_calls++;
    mock_i2c_state.last_delay_ticks = ticks;
}
