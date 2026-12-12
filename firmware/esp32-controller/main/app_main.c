#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "lcd1602.h"
#include "button_manager.h"

#define RELAY_GPIO GPIO_NUM_4
#define LED_DOWN_GPIO GPIO_NUM_18

#define RELAY_ON_LEVEL  1
#define RELAY_OFF_LEVEL 0

static const char *TAG = "CTRL_THERMOSTAT";

static bool relay_on = false;

static void relay_set(bool enabled)
{
    int level = enabled ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL;

    ESP_ERROR_CHECK(gpio_set_level(RELAY_GPIO, level));

    if (relay_on != enabled) {
        relay_on = enabled;

        ESP_LOGI(
            TAG,
            "RELAY: %s",
            relay_on ? "ON" : "OFF"
        );
    }
}

static void relay_init(void)
{
    gpio_config_t config = {
        .pin_bit_mask = (1ULL << RELAY_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&config));
    relay_set(false);
}

static void led_init(void)
{
    gpio_config_t config = {
        .pin_bit_mask = (1ULL << LED_DOWN_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&config));
    ESP_ERROR_CHECK(gpio_set_level(LED_DOWN_GPIO, 0));
}

static void show_idle_screen(void)
{
    lcd1602_write_line(0, "CTRL THERMOSTAT");
    lcd1602_write_line(1, "SYSTEM READY");
}

static void show_button(button_id_t button)
{
    const char *name = button_manager_name(button);

    if (button == BUTTON_ID_SET) {
        lcd1602_write_line(0, "SET: RELAY ON");
        lcd1602_write_line(1, "HOLD TO RUN");
    } else {
        char line[17];

        snprintf(line, sizeof(line), "PULSADOR: %s", name);

        lcd1602_write_line(0, line);
        lcd1602_write_line(1, "PRESIONADO");
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting CTRL Thermostat Core");

    // Inicializar actuadores en estado seguro.
    relay_init();
    led_init();

    // Inicializar componentes de interfaz.
    ESP_ERROR_CHECK(lcd1602_init());
    ESP_ERROR_CHECK(button_manager_init());

    show_idle_screen();

    // No activar relé si SET ya estaba presionado al arrancar.
    bool relay_armed =
        !button_manager_is_pressed(BUTTON_ID_SET);

    ESP_LOGI(TAG, "LCD, buttons, relay and LED initialized");
    ESP_LOGI(TAG, "Hold SET to activate relay");

    bool message_active = false;

    while (true) {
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
        ESP_ERROR_CHECK(
            gpio_set_level(
                LED_DOWN_GPIO,
                down_pressed ? 1 : 0
            )
        );

        // Relé de diagnóstico: sigue a SET.
        if (!set_pressed) {
            relay_set(false);
            relay_armed = true;
        } else if (relay_armed) {
            relay_set(true);
        }

        if (!any_pressed && message_active) {
            show_idle_screen();
            message_active = false;
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
