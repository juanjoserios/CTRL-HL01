#ifndef MOCK_I2C_MASTER_H
#define MOCK_I2C_MASTER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"

#define MOCK_I2C_MAX_TX_SIZE 8U
#define MOCK_I2C_MAX_RX_SIZE 16U

typedef struct {
    esp_err_t new_bus_result;
    esp_err_t add_device_result;
    esp_err_t probe_result;
    esp_err_t transmit_result;
    esp_err_t receive_result;
    esp_err_t remove_device_result;
    esp_err_t delete_bus_result;

    unsigned int new_bus_calls;
    unsigned int add_device_calls;
    unsigned int probe_calls;
    unsigned int transmit_calls;
    unsigned int receive_calls;
    unsigned int remove_device_calls;
    unsigned int delete_bus_calls;
    unsigned int delay_calls;

    bool bus_created;
    bool device_created;

    i2c_master_bus_config_t last_bus_config;
    i2c_device_config_t last_device_config;

    uint16_t last_probe_address;
    int last_probe_timeout_ms;

    uint8_t last_tx_data[MOCK_I2C_MAX_TX_SIZE];
    size_t last_tx_size;
    int last_tx_timeout_ms;

    uint8_t rx_data[MOCK_I2C_MAX_RX_SIZE];
    size_t rx_data_size;
    size_t last_rx_size;
    int last_rx_timeout_ms;

    TickType_t last_delay_ticks;
} mock_i2c_state_t;

extern mock_i2c_state_t mock_i2c_state;

void mock_i2c_reset(void);

void mock_i2c_set_receive_data(
    const uint8_t *data,
    size_t length
);

#endif
