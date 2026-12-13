#ifndef MOCK_DRIVER_I2C_MASTER_H
#define MOCK_DRIVER_I2C_MASTER_H

#include <stddef.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"

typedef int i2c_port_t;

#define I2C_NUM_0 0

typedef struct i2c_master_bus_t *i2c_master_bus_handle_t;
typedef struct i2c_master_dev_t *i2c_master_dev_handle_t;

typedef enum {
    I2C_CLK_SRC_DEFAULT = 0
} i2c_clock_source_t;

typedef enum {
    I2C_ADDR_BIT_LEN_7 = 0
} i2c_addr_bit_len_t;

typedef struct {
    i2c_clock_source_t clk_source;
    i2c_port_t i2c_port;
    gpio_num_t sda_io_num;
    gpio_num_t scl_io_num;
    uint32_t glitch_ignore_cnt;
    struct {
        unsigned int enable_internal_pullup;
    } flags;
} i2c_master_bus_config_t;

typedef struct {
    i2c_addr_bit_len_t dev_addr_length;
    uint16_t device_address;
    uint32_t scl_speed_hz;
} i2c_device_config_t;

esp_err_t i2c_new_master_bus(
    const i2c_master_bus_config_t *config,
    i2c_master_bus_handle_t *ret_handle
);

esp_err_t i2c_master_bus_add_device(
    i2c_master_bus_handle_t bus_handle,
    const i2c_device_config_t *config,
    i2c_master_dev_handle_t *ret_handle
);

esp_err_t i2c_master_probe(
    i2c_master_bus_handle_t bus_handle,
    uint16_t address,
    int timeout_ms
);

esp_err_t i2c_master_transmit(
    i2c_master_dev_handle_t device_handle,
    const uint8_t *data,
    size_t data_size,
    int timeout_ms
);

esp_err_t i2c_master_receive(
    i2c_master_dev_handle_t device_handle,
    uint8_t *data,
    size_t data_size,
    int timeout_ms
);

esp_err_t i2c_master_bus_rm_device(
    i2c_master_dev_handle_t device_handle
);

esp_err_t i2c_del_master_bus(
    i2c_master_bus_handle_t bus_handle
);

#endif
