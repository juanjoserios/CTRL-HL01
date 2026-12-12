#include "sensor_status_ui.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned int tests_run = 0U;
static unsigned int tests_failed = 0U;

#define CHECK(condition) do { \
    tests_run++; \
    if (!(condition)) { \
        tests_failed++; \
        printf("FAIL: %s (line %d)\n", #condition, __LINE__); \
    } \
} while (0)

static void test_initializing_does_not_show_an_error(void)
{
    sensor_status_ui_t ui;

    sensor_status_ui_init(
        &ui,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        0U
    );

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        0U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        100U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);
}

static void test_offline_notice_and_five_second_interval(void)
{
    sensor_status_ui_t ui;

    sensor_status_ui_init(
        &ui,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        0U
    );

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        100U
    ) == SENSOR_STATUS_UI_MESSAGE_OFFLINE);

    CHECK(strcmp(
        sensor_status_ui_message_text(
            SENSOR_STATUS_UI_MESSAGE_OFFLINE
        ),
        "SENSOR OFFLINE"
    ) == 0);

    CHECK(strlen(sensor_status_ui_message_text(
        SENSOR_STATUS_UI_MESSAGE_OFFLINE
    )) <= 16U);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        1599U
    ) == SENSOR_STATUS_UI_MESSAGE_OFFLINE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        1600U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        5099U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        5100U
    ) == SENSOR_STATUS_UI_MESSAGE_OFFLINE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        6600U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);
}

static void test_recovery_message_is_shown_only_once(void)
{
    sensor_status_ui_t ui;

    sensor_status_ui_init(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        1000U
    );

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        2000U
    ) == SENSOR_STATUS_UI_MESSAGE_ONLINE);

    CHECK(strcmp(
        sensor_status_ui_message_text(
            SENSOR_STATUS_UI_MESSAGE_ONLINE
        ),
        "SENSOR ONLINE"
    ) == 0);

    CHECK(strlen(sensor_status_ui_message_text(
        SENSOR_STATUS_UI_MESSAGE_ONLINE
    )) <= 16U);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        3000U
    ) == SENSOR_STATUS_UI_MESSAGE_ONLINE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        3500U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        9000U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);
}

static void test_new_offline_episode_restarts_notifications(void)
{
    sensor_status_ui_t ui;

    sensor_status_ui_init(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        0U
    );

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        10000U
    ) == SENSOR_STATUS_UI_MESSAGE_OFFLINE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        12000U
    ) == SENSOR_STATUS_UI_MESSAGE_ONLINE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        13500U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        14000U
    ) == SENSOR_STATUS_UI_MESSAGE_OFFLINE);
}

static void test_sensor_error_uses_distinct_repeating_message(void)
{
    sensor_status_ui_t ui;

    sensor_status_ui_init(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        0U
    );

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ERROR,
        1000U
    ) == SENSOR_STATUS_UI_MESSAGE_ERROR);

    CHECK(strcmp(
        sensor_status_ui_message_text(
            SENSOR_STATUS_UI_MESSAGE_ERROR
        ),
        "SENSOR ERROR"
    ) == 0);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ERROR,
        2500U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ERROR,
        6000U
    ) == SENSOR_STATUS_UI_MESSAGE_ERROR);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_ONLINE,
        7000U
    ) == SENSOR_STATUS_UI_MESSAGE_ONLINE);
}

static void test_time_counter_wraparound(void)
{
    sensor_status_ui_t ui;
    const uint32_t start = UINT32_MAX - 500U;

    sensor_status_ui_init(
        &ui,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        start
    );

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        start
    ) == SENSOR_STATUS_UI_MESSAGE_OFFLINE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        998U
    ) == SENSOR_STATUS_UI_MESSAGE_OFFLINE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        999U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        4498U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        4499U
    ) == SENSOR_STATUS_UI_MESSAGE_OFFLINE);
}

static void test_null_arguments_are_safe(void)
{
    sensor_status_ui_t ui = {0};

    sensor_status_ui_init(
        NULL,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        0U
    );

    CHECK(sensor_status_ui_update(
        NULL,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        0U
    ) == SENSOR_STATUS_UI_MESSAGE_NONE);

    CHECK(sensor_status_ui_message_text(
        SENSOR_STATUS_UI_MESSAGE_NONE
    )[0] == '\0');

    CHECK(sensor_status_ui_update(
        &ui,
        THERMOSTAT_SENSOR_STATUS_OFFLINE,
        0U
    ) == SENSOR_STATUS_UI_MESSAGE_OFFLINE);
}

int main(void)
{
    test_initializing_does_not_show_an_error();
    test_offline_notice_and_five_second_interval();
    test_recovery_message_is_shown_only_once();
    test_new_offline_episode_restarts_notifications();
    test_sensor_error_uses_distinct_repeating_message();
    test_time_counter_wraparound();
    test_null_arguments_are_safe();

    printf(
        "\nSensor Status UI: %u checks, %u failures\n",
        tests_run,
        tests_failed
    );

    return tests_failed == 0U ? EXIT_SUCCESS : EXIT_FAILURE;
}
