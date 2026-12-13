#include "sht31_protocol.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned int tests_run = 0U;
static unsigned int tests_failed = 0U;

#define CHECK(condition) do { \
    tests_run++; \
    if (!(condition)) { \
        tests_failed++; \
        printf("FAIL: %s (line %d)\n", #condition, __LINE__); \
    } \
} while (0)

static void create_frame(
    uint16_t raw_temperature,
    uint16_t raw_humidity,
    uint8_t frame[6]
)
{
    frame[0] = (uint8_t)(raw_temperature >> 8U);
    frame[1] = (uint8_t)(raw_temperature & 0xFFU);
    frame[2] = sht31_crc8(frame, 2U);

    frame[3] = (uint8_t)(raw_humidity >> 8U);
    frame[4] = (uint8_t)(raw_humidity & 0xFFU);
    frame[5] = sht31_crc8(&frame[3], 2U);
}

static void test_crc_known_vector(void)
{
    const uint8_t data[] = {0xBEU, 0xEFU};

    CHECK(sht31_crc8(data, sizeof(data)) == 0x92U);
}

static void test_crc_null_input(void)
{
    CHECK(sht31_crc8(NULL, 0U) == 0xFFU);
    CHECK(sht31_crc8(NULL, 2U) == 0U);
}

static void test_decode_typical_values(void)
{
    uint8_t frame[6];
    sht31_measurement_t measurement = {0};

    create_frame(32768U, 32768U, frame);

    CHECK(sht31_decode_measurement(
        frame,
        &measurement
    ) == SHT31_PROTOCOL_OK);

    CHECK(measurement.temperature_valid);
    CHECK(measurement.humidity_valid);

    const float expected_temperature =
        -45.0f + (175.0f * 32768.0f / 65535.0f);

    const float expected_humidity =
        100.0f * 32768.0f / 65535.0f;

    CHECK(fabsf(
        measurement.temperature_c - expected_temperature
    ) < 0.001f);

    CHECK(fabsf(
        measurement.relative_humidity_percent - expected_humidity
    ) < 0.001f);
}

static void test_decode_raw_minimum(void)
{
    uint8_t frame[6];
    sht31_measurement_t measurement = {0};

    create_frame(0U, 0U, frame);

    CHECK(sht31_decode_measurement(
        frame,
        &measurement
    ) == SHT31_PROTOCOL_OK);

    CHECK(measurement.temperature_valid);
    CHECK(measurement.humidity_valid);
    CHECK(fabsf(measurement.temperature_c - (-45.0f)) < 0.001f);
    CHECK(fabsf(measurement.relative_humidity_percent) < 0.001f);
}

static void test_decode_raw_maximum(void)
{
    uint8_t frame[6];
    sht31_measurement_t measurement = {0};

    create_frame(65535U, 65535U, frame);

    CHECK(sht31_decode_measurement(
        frame,
        &measurement
    ) == SHT31_PROTOCOL_OK);

    CHECK(measurement.temperature_valid);
    CHECK(measurement.humidity_valid);
    CHECK(fabsf(measurement.temperature_c - 130.0f) < 0.001f);
    CHECK(fabsf(
        measurement.relative_humidity_percent - 100.0f
    ) < 0.001f);
}

static void test_temperature_crc_error_preserves_humidity(void)
{
    uint8_t frame[6];
    sht31_measurement_t measurement = {
        .temperature_c = 123.0f,
        .relative_humidity_percent = 45.0f,
        .temperature_valid = true,
        .humidity_valid = true
    };

    create_frame(32768U, 32768U, frame);
    frame[2] ^= 0x01U;

    CHECK(sht31_decode_measurement(
        frame,
        &measurement
    ) == SHT31_PROTOCOL_TEMPERATURE_CRC_ERROR);

    CHECK(!measurement.temperature_valid);
    CHECK(measurement.humidity_valid);
    CHECK(measurement.temperature_c == 0.0f);

    const float expected_humidity =
        100.0f * 32768.0f / 65535.0f;

    CHECK(fabsf(
        measurement.relative_humidity_percent - expected_humidity
    ) < 0.001f);
}

static void test_humidity_crc_error_preserves_temperature(void)
{
    uint8_t frame[6];
    sht31_measurement_t measurement = {
        .temperature_c = 123.0f,
        .relative_humidity_percent = 45.0f,
        .temperature_valid = true,
        .humidity_valid = true
    };

    create_frame(32768U, 32768U, frame);
    frame[5] ^= 0x01U;

    CHECK(sht31_decode_measurement(
        frame,
        &measurement
    ) == SHT31_PROTOCOL_HUMIDITY_CRC_ERROR);

    CHECK(measurement.temperature_valid);
    CHECK(!measurement.humidity_valid);
    CHECK(measurement.relative_humidity_percent == 0.0f);

    const float expected_temperature =
        -45.0f + (175.0f * 32768.0f / 65535.0f);

    CHECK(fabsf(
        measurement.temperature_c - expected_temperature
    ) < 0.001f);
}

static void test_both_crc_errors(void)
{
    uint8_t frame[6];
    sht31_measurement_t measurement = {0};

    create_frame(32768U, 32768U, frame);
    frame[2] ^= 0x01U;
    frame[5] ^= 0x01U;

    CHECK(sht31_decode_measurement(
        frame,
        &measurement
    ) == SHT31_PROTOCOL_BOTH_CRC_ERROR);

    CHECK(!measurement.temperature_valid);
    CHECK(!measurement.humidity_valid);
}

static void test_invalid_arguments(void)
{
    uint8_t frame[6];
    sht31_measurement_t measurement = {0};

    create_frame(1000U, 2000U, frame);

    CHECK(sht31_decode_measurement(
        NULL,
        &measurement
    ) == SHT31_PROTOCOL_INVALID_ARGUMENT);

    CHECK(sht31_decode_measurement(
        frame,
        NULL
    ) == SHT31_PROTOCOL_INVALID_ARGUMENT);
}

int main(void)
{
    test_crc_known_vector();
    test_crc_null_input();
    test_decode_typical_values();
    test_decode_raw_minimum();
    test_decode_raw_maximum();
    test_temperature_crc_error_preserves_humidity();
    test_humidity_crc_error_preserves_temperature();
    test_both_crc_errors();
    test_invalid_arguments();

    printf(
        "\nSHT31 Protocol: %u checks, %u failures\n",
        tests_run,
        tests_failed
    );

    return tests_failed == 0U ? EXIT_SUCCESS : EXIT_FAILURE;
}
