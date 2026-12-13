#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "lcd1602.h"
#include "button_manager.h"
#include "relay_manager.h"
#include "led_manager.h"

#include "sensor_status_ui.h"
#include "thermostat_controller.h"
#include "sht31_sensor_adapter.h"

#define APP_TARGET_TEMPERATURE_C  24.0f
#define APP_DIFFERENTIAL_C         1.0f

#define CONTROLLER_SAMPLE_PERIOD_MS  500U
#define CONTROLLER_TASK_STACK_SIZE   4096U
#define CONTROLLER_TASK_PRIORITY     5U

static const char *TAG = "CTRL_THERMOSTAT";

/*
 * State published by the controller task and consumed by the UI task.
 *
 * The queue protects the snapshot from concurrent access.
 * The UI never accesses the controller's internal structures.
 */
typedef struct {
    thermostat_sensor_status_t sensor_status;
    thermostat_sensor_error_t sensor_error;
    thermostat_controller_status_t controller_status;

    thermostat_environment_sample_t environment;

    thermostat_mode_t mode;

    bool communication_available;
    bool relay_on;
    bool manual_rearm_required;
    bool actuator_fault_latched;
} controller_ui_snapshot_t;

typedef struct {
    thermostat_mode_t mode;
    bool manual_relay_requested;
} controller_command_t;

static QueueHandle_t controller_state_queue = NULL;
static QueueHandle_t controller_command_queue = NULL;

static uint32_t current_time_ms(void)
{
    return (uint32_t)(
        (uint64_t)xTaskGetTickCount() *
        (uint64_t)portTICK_PERIOD_MS
    );
}

/*
 * This is the only normal application callback allowed to write
 * the physical relay.
 *
 * Thermostat Controller decides whether the relay should be ON/OFF.
 */
static bool controller_relay_write(
    void *context,
    bool relay_on
)
{
    (void)context;

    return relay_manager_set(relay_on) == ESP_OK;
}

static void publish_controller_snapshot(
    QueueHandle_t queue,
    const thermostat_controller_t *controller
)
{
    if (queue == NULL || controller == NULL) {
        return;
    }

    controller_ui_snapshot_t snapshot = {
        .sensor_status = controller->sensor_status,
        .sensor_error = controller->sensor_error,
        .controller_status = controller->last_status,

        .environment = controller->environment,

        .communication_available =
            controller->communication_available,

        .mode = controller->input.mode,

        .relay_on = controller->output.relay_on,

        .manual_rearm_required =
            controller->core_state.manual_rearm_required,

        .actuator_fault_latched =
            controller->actuator_fault_latched
    };

    /*
     * Queue length is exactly one, so xQueueOverwrite keeps
     * only the most recent controller state.
     */
    (void)xQueueOverwrite(queue, &snapshot);
}

/*
 * Dedicated task:
 * - Initializes the SHT31 adapter.
 * - Initializes the portable thermostat controller.
 * - Samples the sensor and executes AUTO control every 500 ms.
 * - Publishes a consistent state snapshot for the LCD task.
 *
 * The SHT31 conversion wait never blocks the UI task.
 */
static void controller_task(void *parameter)
{
    QueueHandle_t queue = (QueueHandle_t)parameter;

    sht31_sensor_adapter_t sensor_adapter = {0};

    const esp_err_t sensor_init_result =
        sht31_sensor_adapter_init_default(&sensor_adapter);

    if (sensor_init_result == ESP_OK) {
        ESP_LOGI(TAG, "SHT31 I2C adapter initialized");

    } else {
        ESP_LOGE(
            TAG,
            "SHT31 initialization failed: %s. Sensor will remain unavailable.",
            esp_err_to_name(sensor_init_result)
        );
    }

    /*
     * Keep the callback available even if I2C initialization fails.
     * In that situation it returns false, allowing the controller
     * to enter OFFLINE and maintain the safe relay state.
     */
    thermostat_sensor_interface_t sensor_interface = {
        .context = &sensor_adapter,
        .read_environment =
            sht31_sensor_adapter_read_environment
    };

    if (sensor_init_result == ESP_OK) {
        /*
         * Populate the interface through the adapter's public API.
         * The fallback above remains valid if this unexpectedly fails.
         */
        (void)sht31_sensor_adapter_get_interface(
            &sensor_adapter,
            &sensor_interface
        );
    }

    const thermostat_relay_interface_t relay_interface = {
        .context = NULL,
        .write_relay = controller_relay_write
    };

    const thermostat_config_t config = {
        .target_temperature_c = APP_TARGET_TEMPERATURE_C,
        .differential_c = APP_DIFFERENTIAL_C
    };

    thermostat_controller_t controller = {0};

    if (!thermostat_controller_init(
            &controller,
            &config,
            THERMOSTAT_MODE_AUTO,
            &sensor_interface,
            &relay_interface
        )) {

        ESP_LOGE(
            TAG,
            "Controller initialization failed. Status=%d",
            (int)controller.last_status
        );

        /*
         * Emergency safe-state retry if initialization could not
         * complete. Normal relay operation remains controller-owned.
         */
        const esp_err_t safe_result = relay_manager_set(false);

        if (safe_result != ESP_OK) {
            ESP_LOGE(
                TAG,
                "Emergency relay OFF request failed: %s",
                esp_err_to_name(safe_result)
            );
        }

        controller_ui_snapshot_t failure_snapshot = {
            .sensor_status = controller.sensor_status,
            .sensor_error = controller.sensor_error,
            .controller_status = controller.last_status,
            .environment = {0},
            .mode = controller.input.mode,
            .communication_available = false,
            .relay_on = false,
            .manual_rearm_required =
                controller.core_state.manual_rearm_required,
            .actuator_fault_latched =
                controller.actuator_fault_latched
        };

        (void)xQueueOverwrite(queue, &failure_snapshot);

        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(
        TAG,
        "Thermostat Controller initialized: AUTO, target=%.1f C, differential=%.1f C",
        (double)APP_TARGET_TEMPERATURE_C,
        (double)APP_DIFFERENTIAL_C
    );

    bool step_error_reported = false;

    thermostat_mode_t applied_mode = THERMOSTAT_MODE_AUTO;
    bool applied_manual_request = false;

    while (true) {
        /*
         * Wait for a new UI command or for the periodic sensor
         * sampling deadline. The one-element queue always keeps
         * the latest requested state.
         *
         * Button changes wake this task immediately.
         */
        controller_command_t requested_command = {0};

        if (xQueueReceive(
                controller_command_queue,
                &requested_command,
                pdMS_TO_TICKS(CONTROLLER_SAMPLE_PERIOD_MS)
            ) == pdTRUE) {

            if (requested_command.mode != applied_mode) {
                if (thermostat_controller_set_mode(
                        &controller,
                        requested_command.mode
                    )) {

                    applied_mode = requested_command.mode;
                    applied_manual_request = false;

                    ESP_LOGI(
                        TAG,
                        "Operating mode changed to %s",
                        applied_mode == THERMOSTAT_MODE_AUTO
                            ? "AUTO"
                            : "MANUAL"
                    );

                } else {
                    ESP_LOGE(
                        TAG,
                        "Failed to change operating mode. Status=%d",
                        (int)controller.last_status
                    );
                }
            }

            if (applied_mode == THERMOSTAT_MODE_MANUAL &&
                requested_command.mode == applied_mode &&
                requested_command.manual_relay_requested !=
                    applied_manual_request) {

                if (thermostat_controller_set_manual_relay(
                        &controller,
                        requested_command.manual_relay_requested
                    )) {

                    applied_manual_request =
                        requested_command.manual_relay_requested;

                    ESP_LOGI(
                        TAG,
                        "Manual relay request: %s",
                        applied_manual_request ? "ON" : "OFF"
                    );

                } else {
                    ESP_LOGE(
                        TAG,
                        "Manual relay request rejected. Status=%d",
                        (int)controller.last_status
                    );
                }
            }
        }

        const bool step_success =
            thermostat_controller_step(&controller);

        if (!step_success && !step_error_reported) {
            ESP_LOGE(
                TAG,
                "Controller step failed. Status=%d, actuator_fault=%d",
                (int)controller.last_status,
                (int)controller.actuator_fault_latched
            );

            step_error_reported = true;

        } else if (step_success) {
            step_error_reported = false;
        }

        publish_controller_snapshot(queue, &controller);

        /*
         * The next iteration blocks on the command queue.
         * It wakes immediately for button changes or after
         * the configured periodic sampling interval.
         */
    }
}

/*
 * LCD line updates are performed only when the text changes.
 * The HD44780 is not continuously rewritten.
 */
static void write_lcd_line_if_changed(
    uint8_t row,
    const char *text,
    char previous_text[17]
)
{
    char bounded_text[17] = {0};

    (void)snprintf(
        bounded_text,
        sizeof(bounded_text),
        "%s",
        text != NULL ? text : ""
    );

    if (strcmp(previous_text, bounded_text) != 0) {
        lcd1602_write_line(row, bounded_text);

        (void)memcpy(
            previous_text,
            bounded_text,
            sizeof(bounded_text)
        );
    }
}

static void format_temperature_line(
    const controller_ui_snapshot_t *snapshot,
    char line[17]
)
{
    if (snapshot->environment.temperature_valid) {
        (void)snprintf(
            line,
            17U,
            "TEMP: %.1f C",
            (double)snapshot->environment.temperature_c
        );
    } else {
        (void)snprintf(line, 17U, "TEMP: --.- C");
    }
}

static const char *button_message(
    button_id_t button,
    thermostat_mode_t requested_mode
)
{
    switch (button) {
        case BUTTON_ID_SET:
            return requested_mode == THERMOSTAT_MODE_MANUAL
                ? "SET: RELAY HOLD"
                : "SET: MANUAL ONLY";

        case BUTTON_ID_UP:
            return "UP: CHANGE MODE";

        case BUTTON_ID_DOWN:
            return "DOWN: LED TEST";

        case BUTTON_ID_COUNT:
        default:
            return "BUTTON";
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting CTRL Thermostat Core");

    /*
     * Hardware initialization.
     * The relay is explicitly placed in its safe OFF state first.
     */
    ESP_ERROR_CHECK(relay_manager_init());
    ESP_ERROR_CHECK(led_manager_init());

    ESP_ERROR_CHECK(lcd1602_init());
    ESP_ERROR_CHECK(button_manager_init());

    controller_state_queue = xQueueCreate(
        1U,
        sizeof(controller_ui_snapshot_t)
    );

    controller_command_queue = xQueueCreate(
        1U,
        sizeof(controller_command_t)
    );

    if (controller_state_queue == NULL ||
        controller_command_queue == NULL) {

        ESP_LOGE(TAG, "Failed to create application queues");

        (void)relay_manager_set(false);

        if (controller_state_queue != NULL) {
            vQueueDelete(controller_state_queue);
            controller_state_queue = NULL;
        }

        if (controller_command_queue != NULL) {
            vQueueDelete(controller_command_queue);
            controller_command_queue = NULL;
        }

        return;
    }

    const controller_ui_snapshot_t initial_snapshot = {
        .sensor_status = THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        .sensor_error = THERMOSTAT_SENSOR_ERROR_NONE,
        .controller_status =
            THERMOSTAT_CONTROLLER_STATUS_NOT_INITIALIZED,
        .environment = {0},
        .mode = THERMOSTAT_MODE_AUTO,
        .communication_available = false,
        .relay_on = false,
        .manual_rearm_required = false,
        .actuator_fault_latched = false
    };

    const controller_command_t initial_command = {
        .mode = THERMOSTAT_MODE_AUTO,
        .manual_relay_requested = false
    };

    (void)xQueueOverwrite(
        controller_state_queue,
        &initial_snapshot
    );

    (void)xQueueOverwrite(
        controller_command_queue,
        &initial_command
    );

    const BaseType_t task_result = xTaskCreate(
        controller_task,
        "thermostat_ctrl",
        CONTROLLER_TASK_STACK_SIZE,
        (void *)controller_state_queue,
        CONTROLLER_TASK_PRIORITY,
        NULL
    );

    if (task_result != pdPASS) {
        ESP_LOGE(TAG, "Failed to create thermostat controller task");

        const esp_err_t safe_result = relay_manager_set(false);

        if (safe_result != ESP_OK) {
            ESP_LOGE(
                TAG,
                "Relay safe OFF request failed: %s",
                esp_err_to_name(safe_result)
            );
        }

        vQueueDelete(controller_state_queue);
        controller_state_queue = NULL;

        vQueueDelete(controller_command_queue);
        controller_command_queue = NULL;

        return;
    }

    ESP_LOGI(TAG, "Controller task started");
    ESP_LOGI(TAG, "LCD and button interface started");
    ESP_LOGI(TAG, "AUTO mode is active; SET cannot directly operate the relay");

    sensor_status_ui_t sensor_ui;

    sensor_status_ui_init(
        &sensor_ui,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        current_time_ms()
    );

    thermostat_sensor_status_t last_logged_sensor_status =
        THERMOSTAT_SENSOR_STATUS_INITIALIZING;

    controller_ui_snapshot_t snapshot = initial_snapshot;

    char displayed_line0[17] = {0};
    char displayed_line1[17] = {0};

    bool button_screen_active = false;
    button_id_t active_button = BUTTON_ID_SET;

    /*
     * UI-owned desired state. Only the controller task applies it.
     */
    thermostat_mode_t requested_mode = THERMOSTAT_MODE_AUTO;
    bool manual_set_armed = false;

    controller_command_t last_published_command = {
        .mode = THERMOSTAT_MODE_AUTO,
        .manual_relay_requested = false
    };

    while (true) {
        /*
         * Read the latest complete snapshot without blocking.
         * No controller internals are accessed from this task.
         */
        (void)xQueuePeek(
            controller_state_queue,
            &snapshot,
            0
        );

        button_event_t events[BUTTON_ID_COUNT];

        const size_t event_count = button_manager_poll(
            events,
            BUTTON_ID_COUNT
        );

        for (size_t i = 0U; i < event_count; i++) {
            const button_event_t *event = &events[i];

            const char *name =
                button_manager_name(event->button);

            if (event->type == BUTTON_EVENT_PRESSED) {
                ESP_LOGI(TAG, "%s PRESIONADO", name);

                active_button = event->button;
                button_screen_active = true;

                if (event->button == BUTTON_ID_SET) {
                    /*
                     * SET is accepted only when the user pressed it
                     * after MANUAL mode was already selected.
                     */
                    manual_set_armed =
                        requested_mode == THERMOSTAT_MODE_MANUAL;

                    if (manual_set_armed) {
                        ESP_LOGI(
                            TAG,
                            "MANUAL relay requested while SET is held"
                        );
                    } else {
                        ESP_LOGI(
                            TAG,
                            "SET ignored for relay control in AUTO mode"
                        );
                    }

                } else if (event->button == BUTTON_ID_UP) {
                    requested_mode =
                        requested_mode == THERMOSTAT_MODE_AUTO
                            ? THERMOSTAT_MODE_MANUAL
                            : THERMOSTAT_MODE_AUTO;

                    /*
                     * A held SET must never carry across a mode change.
                     */
                    manual_set_armed = false;

                    ESP_LOGI(
                        TAG,
                        "Requested mode: %s",
                        requested_mode == THERMOSTAT_MODE_AUTO
                            ? "AUTO"
                            : "MANUAL"
                    );
                }

            } else {
                ESP_LOGI(TAG, "%s LIBERADO", name);

                if (event->button == BUTTON_ID_SET) {
                    manual_set_armed = false;
                }
            }
        }

        const bool down_pressed =
            button_manager_is_pressed(BUTTON_ID_DOWN);

        const bool any_pressed =
            button_manager_is_pressed(BUTTON_ID_SET) ||
            button_manager_is_pressed(BUTTON_ID_UP) ||
            down_pressed;

        if (!any_pressed) {
            button_screen_active = false;
        }

        /*
         * Publish only when the requested state changes.
         * The one-element queue retains the latest intent, so a
         * release command supersedes an older ON request safely.
         */
        const controller_command_t requested_command = {
            .mode = requested_mode,
            .manual_relay_requested =
                requested_mode == THERMOSTAT_MODE_MANUAL &&
                manual_set_armed &&
                button_manager_is_pressed(BUTTON_ID_SET)
        };

        if (requested_command.mode != last_published_command.mode ||
            requested_command.manual_relay_requested !=
                last_published_command.manual_relay_requested) {

            if (xQueueOverwrite(
                    controller_command_queue,
                    &requested_command
                ) == pdTRUE) {

                last_published_command = requested_command;
            }
        }

        /*
         * DOWN remains a diagnostic LED control.
         * It has no connection to the thermostat relay.
         */
        ESP_ERROR_CHECK(led_manager_set(down_pressed));

        if (snapshot.sensor_status != last_logged_sensor_status) {
            ESP_LOGI(
                TAG,
                "Sensor status changed: %d -> %d",
                (int)last_logged_sensor_status,
                (int)snapshot.sensor_status
            );

            last_logged_sensor_status = snapshot.sensor_status;
        }

        const sensor_status_ui_message_t sensor_message =
            sensor_status_ui_update(
                &sensor_ui,
                snapshot.sensor_status,
                current_time_ms()
            );

        char line0[17] = {0};
        char line1[17] = {0};

        /*
         * Temperature remains visible as unavailable whenever
         * the controller has no valid temperature measurement.
         */
        format_temperature_line(&snapshot, line0);

        if (button_screen_active) {
            (void)snprintf(
                line1,
                sizeof(line1),
                "%s",
                button_message(active_button, requested_mode)
            );
        } else if (snapshot.mode == THERMOSTAT_MODE_AUTO) {
            (void)snprintf(
                line1,
                sizeof(line1),
                "AUTO SP:%.1fC",
                (double)APP_TARGET_TEMPERATURE_C
            );
        } else if (snapshot.manual_rearm_required) {
            (void)snprintf(
                line1,
                sizeof(line1),
                "MANUAL REARM"
            );
        } else {
            (void)snprintf(
                line1,
                sizeof(line1),
                "MANUAL RELAY %s",
                snapshot.relay_on ? "ON" : "OFF"
            );
        }

        /*
         * Sensor notices have priority over button messages.
         * OFFLINE/ERROR/ONLINE notices remain non-blocking.
         */
        if (sensor_message != SENSOR_STATUS_UI_MESSAGE_NONE) {
            (void)snprintf(
                line1,
                sizeof(line1),
                "%s",
                sensor_status_ui_message_text(sensor_message)
            );
        }

        write_lcd_line_if_changed(0U, line0, displayed_line0);
        write_lcd_line_if_changed(1U, line1, displayed_line1);

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
