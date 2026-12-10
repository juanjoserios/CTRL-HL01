#ifndef THERMOSTAT_IO_H
#define THERMOSTAT_IO_H

#include <stdbool.h>

/*
 * Environmental sample acquired from a sensor.
 *
 * Temperature and humidity validity are independent.
 * A successful transport operation does not guarantee that
 * both measurements are valid.
 */
typedef struct {
    float temperature_c;
    float relative_humidity_percent;

    bool temperature_valid;
    bool humidity_valid;
} thermostat_environment_sample_t;

/*
 * Sensor interface.
 *
 * Returns true when the communication/acquisition transaction succeeds.
 * Individual measurement validity is reported in the sample.
 */
typedef bool (*thermostat_sensor_read_environment_fn)(
    void *context,
    thermostat_environment_sample_t *sample
);

typedef struct {
    void *context;
    thermostat_sensor_read_environment_fn read_environment;
} thermostat_sensor_interface_t;

/*
 * Relay interface.
 *
 * Returns true when the requested output operation succeeds.
 * This does not imply physical contact feedback.
 */
typedef bool (*thermostat_relay_write_fn)(
    void *context,
    bool relay_on
);

typedef struct {
    void *context;
    thermostat_relay_write_fn write_relay;
} thermostat_relay_interface_t;

#endif
