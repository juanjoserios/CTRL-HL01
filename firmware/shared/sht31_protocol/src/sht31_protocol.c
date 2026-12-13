#include "sht31_protocol.h"

#define SHT31_CRC_INITIAL 0xFFU
#define SHT31_CRC_POLYNOMIAL 0x31U

uint8_t sht31_crc8(const uint8_t *data, size_t length)
{
    if (data == NULL && length != 0U) {
        return 0U;
    }

    uint8_t crc = SHT31_CRC_INITIAL;

    for (size_t i = 0U; i < length; i++) {
        crc ^= data[i];

        for (unsigned int bit = 0U; bit < 8U; bit++) {
            if ((crc & 0x80U) != 0U) {
                crc = (uint8_t)(
                    (crc << 1U) ^ SHT31_CRC_POLYNOMIAL
                );
            } else {
                crc = (uint8_t)(crc << 1U);
            }
        }
    }

    return crc;
}

sht31_protocol_status_t sht31_decode_measurement(
    const uint8_t frame[6],
    sht31_measurement_t *measurement
)
{
    if (frame == NULL || measurement == NULL) {
        return SHT31_PROTOCOL_INVALID_ARGUMENT;
    }

    sht31_measurement_t decoded = {0};

    const bool temperature_crc_valid =
        sht31_crc8(frame, 2U) == frame[2];

    const bool humidity_crc_valid =
        sht31_crc8(&frame[3], 2U) == frame[5];

    if (temperature_crc_valid) {
        const uint16_t raw_temperature =
            (uint16_t)(((uint16_t)frame[0] << 8U) | frame[1]);

        decoded.temperature_c =
            -45.0f +
            (175.0f * (float)raw_temperature / 65535.0f);

        decoded.temperature_valid = true;
    }

    if (humidity_crc_valid) {
        const uint16_t raw_humidity =
            (uint16_t)(((uint16_t)frame[3] << 8U) | frame[4]);

        decoded.relative_humidity_percent =
            100.0f * (float)raw_humidity / 65535.0f;

        decoded.humidity_valid = true;
    }

    /*
     * Publish both results together.
     * The validity flags identify which values are usable.
     */
    *measurement = decoded;

    if (!temperature_crc_valid && !humidity_crc_valid) {
        return SHT31_PROTOCOL_BOTH_CRC_ERROR;
    }

    if (!temperature_crc_valid) {
        return SHT31_PROTOCOL_TEMPERATURE_CRC_ERROR;
    }

    if (!humidity_crc_valid) {
        return SHT31_PROTOCOL_HUMIDITY_CRC_ERROR;
    }

    return SHT31_PROTOCOL_OK;
}
