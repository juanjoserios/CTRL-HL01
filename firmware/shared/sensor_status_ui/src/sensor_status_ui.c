#include "sensor_status_ui.h"

#include <stddef.h>

static bool deadline_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    /*
     * Supports uint32_t millisecond counter wraparound.
     * All configured intervals are much smaller than 2^31 ms.
     */
    return (uint32_t)(now_ms - deadline_ms) < UINT32_C(0x80000000);
}

static void start_message(
    sensor_status_ui_t *ui,
    sensor_status_ui_message_t message,
    uint32_t now_ms
)
{
    ui->active_message = message;
    ui->message_expires_ms =
        now_ms + SENSOR_STATUS_UI_MESSAGE_DURATION_MS;
}

static sensor_status_ui_message_t message_for_status(
    thermostat_sensor_status_t status
)
{
    switch (status) {
        case THERMOSTAT_SENSOR_STATUS_OFFLINE:
            return SENSOR_STATUS_UI_MESSAGE_OFFLINE;

        case THERMOSTAT_SENSOR_STATUS_ERROR:
            return SENSOR_STATUS_UI_MESSAGE_ERROR;

        default:
            return SENSOR_STATUS_UI_MESSAGE_NONE;
    }
}

void sensor_status_ui_init(
    sensor_status_ui_t *ui,
    thermostat_sensor_status_t initial_status,
    uint32_t now_ms
)
{
    if (ui == NULL) {
        return;
    }

    *ui = (sensor_status_ui_t){0};
    ui->initialized = true;
    ui->last_status = initial_status;

    const sensor_status_ui_message_t initial_message =
        message_for_status(initial_status);

    if (initial_message != SENSOR_STATUS_UI_MESSAGE_NONE) {
        start_message(ui, initial_message, now_ms);
        ui->next_notice_ms =
            now_ms + SENSOR_STATUS_UI_OFFLINE_INTERVAL_MS;
    }
}

sensor_status_ui_message_t sensor_status_ui_update(
    sensor_status_ui_t *ui,
    thermostat_sensor_status_t status,
    uint32_t now_ms
)
{
    if (ui == NULL) {
        return SENSOR_STATUS_UI_MESSAGE_NONE;
    }

    if (!ui->initialized) {
        sensor_status_ui_init(ui, status, now_ms);
        return ui->active_message;
    }

    if (status != ui->last_status) {
        const thermostat_sensor_status_t previous_status =
            ui->last_status;

        ui->last_status = status;
        ui->active_message = SENSOR_STATUS_UI_MESSAGE_NONE;
        ui->next_notice_ms = 0U;
        ui->message_expires_ms = 0U;

        if (status == THERMOSTAT_SENSOR_STATUS_ONLINE) {
            if (previous_status == THERMOSTAT_SENSOR_STATUS_OFFLINE ||
                previous_status == THERMOSTAT_SENSOR_STATUS_ERROR) {
                start_message(
                    ui,
                    SENSOR_STATUS_UI_MESSAGE_ONLINE,
                    now_ms
                );
            }
        } else {
            const sensor_status_ui_message_t message =
                message_for_status(status);

            if (message != SENSOR_STATUS_UI_MESSAGE_NONE) {
                start_message(ui, message, now_ms);
                ui->next_notice_ms =
                    now_ms + SENSOR_STATUS_UI_OFFLINE_INTERVAL_MS;
            }
        }
    } else if (
        status == THERMOSTAT_SENSOR_STATUS_OFFLINE ||
        status == THERMOSTAT_SENSOR_STATUS_ERROR
    ) {
        if (deadline_reached(now_ms, ui->next_notice_ms)) {
            const sensor_status_ui_message_t message =
                message_for_status(status);

            start_message(ui, message, now_ms);
            ui->next_notice_ms =
                now_ms + SENSOR_STATUS_UI_OFFLINE_INTERVAL_MS;
        }
    }

    if (ui->active_message != SENSOR_STATUS_UI_MESSAGE_NONE &&
        deadline_reached(now_ms, ui->message_expires_ms)) {
        ui->active_message = SENSOR_STATUS_UI_MESSAGE_NONE;
    }

    return ui->active_message;
}

const char *sensor_status_ui_message_text(
    sensor_status_ui_message_t message
)
{
    switch (message) {
        case SENSOR_STATUS_UI_MESSAGE_OFFLINE:
            return "SENSOR OFFLINE";

        case SENSOR_STATUS_UI_MESSAGE_ERROR:
            return "SENSOR ERROR";

        case SENSOR_STATUS_UI_MESSAGE_ONLINE:
            return "SENSOR ONLINE";

        case SENSOR_STATUS_UI_MESSAGE_NONE:
        default:
            return "";
    }
}
