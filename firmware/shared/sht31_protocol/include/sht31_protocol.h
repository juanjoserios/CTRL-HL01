#ifndef SHT31_PROTOCOL_H
#define SHT31_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    SHT31_PROTOCOL_OK = 0,
    SHT31_PROTOCOL_INVALID_ARGUMENT,
    SHT31_PROTOCOL_TEMPERATURE_CRC_ERROR,
    SHT31_PROTOCOL_HUMIDITY_CRC_ERROR,
    SHT31_PROTOCOL_BOTH_CRC_ERROR
} sht31_protocol_status_t;

typedef struct {
    float temperature_c;
    float relative_humidity_percent;

    bool temperature_valid;
    bool humidity_valid;
} sht31_measurement_t;

/*
 * Sensirion SHT3x-DIS CRC-8.
 * Polynomial: 0x31
 * Initial value: 0xFF
 * Final XOR: 0x00
 */
uint8_t sht31_crc8(const uint8_t *data, size_t length);

/*
 * Decode the six-byte SHT31 measurement frame:
 *
 * [T_MSB] [T_LSB] [T_CRC] [RH_MSB] [RH_LSB] [RH_CRC]
 *
 * Temperature and humidity CRC are checked independently.
 *
 * A valid measurement is decoded even when the other measurement
 * has an invalid CRC.
 *
 * Invalid measurements are returned as zero with their validity
 * flag set to false.
 */
sht31_protocol_status_t sht31_decode_measurement(
    const uint8_t frame[6],
    sht31_measurement_t *measurement
);

#endif
