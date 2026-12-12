#ifndef SENSOR_STATUS_UI_H
#define SENSOR_STATUS_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "thermostat_io.h"

#define SENSOR_STATUS_UI_OFFLINE_INTERVAL_MS 5000U
#define SENSOR_STATUS_UI_MESSAGE_DURATION_MS 1500U

typedef enum {
    SENSOR_STATUS_UI_MESSAGE_NONE = 0,
    SENSOR_STATUS_UI_MESSAGE_OFFLINE,
    SENSOR_STATUS_UI_MESSAGE_ERROR,
    SENSOR_STATUS_UI_MESSAGE_ONLINE
} sensor_status_ui_message_t;

typedef struct {
    thermostat_sensor_status_t last_status;
    sensor_status_ui_message_t active_message;

    uint32_t next_notice_ms;
    uint32_t message_expires_ms;

    bool initialized;
} sensor_status_ui_t;

void sensor_status_ui_init(
    sensor_status_ui_t *ui,
    thermostat_sensor_status_t initial_status,
    uint32_t now_ms
);

/*
 * Updates the presentation state without blocking.
 *
 * OFFLINE and ERROR notices are shown immediately on transition
 * and repeated every five seconds.
 *
 * ONLINE is shown once after recovery from OFFLINE or ERROR.
 */
sensor_status_ui_message_t sensor_status_ui_update(
    sensor_status_ui_t *ui,
    thermostat_sensor_status_t status,
    uint32_t now_ms
);

/* LCD 1602-compatible message text (maximum 16 characters). */
const char *sensor_status_ui_message_text(
    sensor_status_ui_message_t message
);

#endif
