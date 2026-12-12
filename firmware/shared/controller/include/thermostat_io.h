#ifndef THERMOSTAT_IO_H
#define THERMOSTAT_IO_H

#include <stdbool.h>

typedef enum {
    THERMOSTAT_SENSOR_STATUS_UNKNOWN = 0,
    THERMOSTAT_SENSOR_STATUS_INITIALIZING,
    THERMOSTAT_SENSOR_STATUS_ONLINE,
    THERMOSTAT_SENSOR_STATUS_OFFLINE,
    THERMOSTAT_SENSOR_STATUS_ERROR
} thermostat_sensor_status_t;

typedef enum {
    THERMOSTAT_SENSOR_ERROR_NONE = 0,
    THERMOSTAT_SENSOR_ERROR_COMMUNICATION,
    THERMOSTAT_SENSOR_ERROR_TEMPERATURE_REPORTED_INVALID,
    THERMOSTAT_SENSOR_ERROR_TEMPERATURE_NOT_FINITE,
    THERMOSTAT_SENSOR_ERROR_TEMPERATURE_OUT_OF_RANGE,
    THERMOSTAT_SENSOR_ERROR_HUMIDITY_REPORTED_INVALID,
    THERMOSTAT_SENSOR_ERROR_HUMIDITY_NOT_FINITE,
    THERMOSTAT_SENSOR_ERROR_HUMIDITY_OUT_OF_RANGE
} thermostat_sensor_error_t;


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
