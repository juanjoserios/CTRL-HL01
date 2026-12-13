#ifndef SHT31_SENSOR_ADAPTER_H
#define SHT31_SENSOR_ADAPTER_H

#include <stdbool.h>

#include "esp_err.h"
#include "sht31_i2c.h"
#include "thermostat_io.h"

/*
 * Adapter between the physical SHT31 driver and the portable
 * thermostat_sensor_interface_t.
 *
 * Zero-initialize this structure before its first use.
 * Deinitialize it before reusing it.
 */
typedef struct {
    sht31_i2c_t sht31;
    bool initialized;
} sht31_sensor_adapter_t;

/*
 * Initialize the adapter using an explicit I2C configuration.
 */
esp_err_t sht31_sensor_adapter_init(
    sht31_sensor_adapter_t *adapter,
    const sht31_i2c_config_t *config
);

/*
 * Initialize using the default ESP32-S3 configuration:
 * I2C_NUM_0, GPIO 8/9, 100 kHz, address 0x44.
 */
esp_err_t sht31_sensor_adapter_init_default(
    sht31_sensor_adapter_t *adapter
);

/*
 * Probe the configured sensor address.
 */
esp_err_t sht31_sensor_adapter_probe(
    sht31_sensor_adapter_t *adapter
);

/*
 * Read callback compatible with thermostat_sensor_interface_t.
 *
 * Returns false only when communication/acquisition fails.
 * Returns true when I2C acquisition succeeds, even if one or both
 * measurements have invalid CRCs.
 *
 * Temperature and humidity validity are independent.
 * Invalid values are returned as zero with validity=false.
 */
bool sht31_sensor_adapter_read_environment(
    void *context,
    thermostat_environment_sample_t *sample
);

/*
 * Populate an existing thermostat sensor interface.
 */
bool sht31_sensor_adapter_get_interface(
    sht31_sensor_adapter_t *adapter,
    thermostat_sensor_interface_t *sensor_interface
);

/*
 * Release I2C resources.
 */
esp_err_t sht31_sensor_adapter_deinit(
    sht31_sensor_adapter_t *adapter
);

#endif
