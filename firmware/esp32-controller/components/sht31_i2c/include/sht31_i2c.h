#ifndef SHT31_I2C_H
#define SHT31_I2C_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "sht31_protocol.h"

#define SHT31_I2C_DEFAULT_ADDRESS       0x44U
#define SHT31_I2C_DEFAULT_SDA_GPIO      GPIO_NUM_8
#define SHT31_I2C_DEFAULT_SCL_GPIO      GPIO_NUM_9
#define SHT31_I2C_DEFAULT_FREQUENCY_HZ  100000U

#define SHT31_I2C_MEASUREMENT_WAIT_MS   20U
#define SHT31_I2C_TRANSFER_TIMEOUT_MS   100

typedef struct {
    i2c_port_t i2c_port;
    gpio_num_t sda_gpio;
    gpio_num_t scl_gpio;
    uint32_t frequency_hz;
    uint8_t device_address;
    bool enable_internal_pullup;
} sht31_i2c_config_t;

/*
 * This structure must be zero-initialized before its first use.
 * The component owns the I2C bus and device handles it creates.
 */
typedef struct {
    i2c_master_bus_handle_t bus_handle;
    i2c_master_dev_handle_t device_handle;
    uint8_t device_address;
    bool initialized;
} sht31_i2c_t;

/*
 * Prepare default ESP32-S3 configuration:
 * I2C_NUM_0, SDA GPIO 8, SCL GPIO 9, 100 kHz, address 0x44.
 */
void sht31_i2c_get_default_config(
    sht31_i2c_config_t *config
);

/*
 * Allocate and configure the I2C bus and SHT31 device.
 * Does not probe the physical sensor.
 */
esp_err_t sht31_i2c_init(
    sht31_i2c_t *sensor,
    const sht31_i2c_config_t *config
);

/*
 * Check whether the configured I2C address acknowledges.
 */
esp_err_t sht31_i2c_probe(
    sht31_i2c_t *sensor
);

/*
 * Trigger a high-repeatability, no-clock-stretching measurement,
 * wait for conversion, and receive the six-byte frame.
 *
 * ESP_OK means the I2C transaction succeeded.
 * CRC validity is reported independently by measurement and
 * protocol_status. A CRC error is not an I2C communication error.
 *
 * protocol_status is meaningful only when ESP_OK is returned.
 *
 * This function must be called from a FreeRTOS task, not an ISR.
 */
esp_err_t sht31_i2c_read_measurement(
    sht31_i2c_t *sensor,
    sht31_measurement_t *measurement,
    sht31_protocol_status_t *protocol_status
);

/*
 * Remove the device and release the bus.
 */
esp_err_t sht31_i2c_deinit(
    sht31_i2c_t *sensor
);

#endif
