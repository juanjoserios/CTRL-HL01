#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>

#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "lcd1602.h"
#include "button_manager.h"
#include "relay_manager.h"
#include "led_manager.h"
#include "sensor_status_ui.h"


static const char *TAG = "CTRL_THERMOSTAT";



static char base_line2[17] = "SYSTEM READY";

static void write_base_line2(const char *text)
{
    (void)snprintf(base_line2, sizeof(base_line2), "%s", text);
    lcd1602_write_line(1, base_line2);
}

static void show_idle_screen(void)
{
    lcd1602_write_line(0, "CTRL THERMOSTAT");
    write_base_line2("SYSTEM READY");
}

static void show_button(button_id_t button)
{
    const char *name = button_manager_name(button);

    if (button == BUTTON_ID_SET) {
        lcd1602_write_line(0, "SET: RELAY ON");
        write_base_line2("HOLD TO RUN");
    } else {
        char line[17];

        snprintf(line, sizeof(line), "PULSADOR: %s", name);

        lcd1602_write_line(0, line);
        write_base_line2("PRESIONADO");
    }
}

static uint32_t current_time_ms(void)
{
    return (uint32_t)(
        (uint64_t)xTaskGetTickCount() *
        (uint64_t)portTICK_PERIOD_MS
    );
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting CTRL Thermostat Core");

    // Inicializar actuadores en estado seguro.
    ESP_ERROR_CHECK(relay_manager_init());
    ESP_ERROR_CHECK(led_manager_init());

    // Inicializar componentes de interfaz.
    ESP_ERROR_CHECK(lcd1602_init());
    ESP_ERROR_CHECK(button_manager_init());

    show_idle_screen();

    // Sensor simulado: comienza desconectado.
    thermostat_sensor_status_t simulated_sensor_status =
        THERMOSTAT_SENSOR_STATUS_OFFLINE;

    sensor_status_ui_t sensor_ui;

    sensor_status_ui_init(
        &sensor_ui,
        THERMOSTAT_SENSOR_STATUS_INITIALIZING,
        current_time_ms()
    );

    sensor_status_ui_message_t displayed_sensor_message =
        SENSOR_STATUS_UI_MESSAGE_NONE;

    // No activar relé si SET ya estaba presionado al arrancar.
    bool relay_armed =
        !button_manager_is_pressed(BUTTON_ID_SET);

    ESP_LOGI(TAG, "LCD, buttons, relay and LED initialized");
    ESP_LOGI(TAG, "Hold SET to activate relay");

    bool message_active = false;

    while (true) {
        bool base_screen_changed = false;

        button_event_t events[BUTTON_ID_COUNT];

        size_t event_count = button_manager_poll(
            events,
            BUTTON_ID_COUNT
        );

        for (size_t i = 0; i < event_count; i++) {
            button_event_t *event = &events[i];

            const char *name =
                button_manager_name(event->button);

            if (event->type == BUTTON_EVENT_PRESSED) {
                ESP_LOGI(TAG, "%s PRESIONADO", name);
                show_button(event->button);
                message_active = true;
                base_screen_changed = true;

                /*
                 * TEMPORARY TEST:
                 * UP simulates sensor recovery/disconnection.
                 * The real SHT31 driver will replace this later.
                 */
                if (event->button == BUTTON_ID_UP) {
                    simulated_sensor_status =
                        (simulated_sensor_status ==
                         THERMOSTAT_SENSOR_STATUS_ONLINE)
                        ? THERMOSTAT_SENSOR_STATUS_OFFLINE
                        : THERMOSTAT_SENSOR_STATUS_ONLINE;

                    ESP_LOGW(
                        TAG,
                        "SIMULATED SENSOR: %s",
                        simulated_sensor_status ==
                            THERMOSTAT_SENSOR_STATUS_ONLINE
                            ? "ONLINE"
                            : "OFFLINE"
                    );
                }
            } else {
                ESP_LOGI(TAG, "%s LIBERADO", name);
            }
        }

        bool set_pressed =
            button_manager_is_pressed(BUTTON_ID_SET);

        bool down_pressed =
            button_manager_is_pressed(BUTTON_ID_DOWN);

        bool any_pressed =
            set_pressed ||
            button_manager_is_pressed(BUTTON_ID_UP) ||
            down_pressed;

        // LED de diagnóstico: sigue a DOWN.
        ESP_ERROR_CHECK(led_manager_set(down_pressed));

        // Relé de diagnóstico: sigue a SET.
        if (!set_pressed) {
            ESP_ERROR_CHECK(relay_manager_set(false));
            relay_armed = true;
        } else if (relay_armed) {
            ESP_ERROR_CHECK(relay_manager_set(true));
        }

        if (!any_pressed && message_active) {
            show_idle_screen();
            message_active = false;
            base_screen_changed = true;
        }

        // Non-blocking sensor status notification.
        const sensor_status_ui_message_t sensor_message =
            sensor_status_ui_update(
                &sensor_ui,
                simulated_sensor_status,
                current_time_ms()
            );

        /*
         * Only update the LCD when the message or base screen changes.
         * This avoids continuously rewriting the display.
         */
        if (sensor_message != displayed_sensor_message ||
            base_screen_changed) {

            if (sensor_message == SENSOR_STATUS_UI_MESSAGE_NONE) {
                lcd1602_write_line(1, base_line2);
            } else {
                lcd1602_write_line(
                    1,
                    sensor_status_ui_message_text(sensor_message)
                );
            }

            displayed_sensor_message = sensor_message;
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
