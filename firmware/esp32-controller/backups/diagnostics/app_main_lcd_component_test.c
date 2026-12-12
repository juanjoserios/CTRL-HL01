#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "lcd1602.h"

#define BUTTON_SET  GPIO_NUM_15
#define BUTTON_UP   GPIO_NUM_16
#define BUTTON_DOWN GPIO_NUM_17

#define RELAY_GPIO GPIO_NUM_4
#define LED_DOWN_GPIO GPIO_NUM_18

#define DEBOUNCE_MS 35

#define RELAY_ON_LEVEL  1
#define RELAY_OFF_LEVEL 0

static const char *TAG = "CTRL_THERMOSTAT";

typedef struct {
    gpio_num_t pin;
    const char *name;
    int stable_level;
    int last_raw_level;
    TickType_t last_change;
} button_t;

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

static void init_buttons(button_t *buttons, size_t count)
{
    uint64_t mask = 0;

    for (size_t i = 0; i < count; i++) {
        mask |= (1ULL << buttons[i].pin);
    }

    gpio_config_t config = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&config));

    for (size_t i = 0; i < count; i++) {
        int level = gpio_get_level(buttons[i].pin);

        buttons[i].stable_level = level;
        buttons[i].last_raw_level = level;
        buttons[i].last_change = xTaskGetTickCount();
    }
}

static void show_idle_screen(void)
{
    lcd1602_write_line(0, "CTRL THERMOSTAT");
    lcd1602_write_line(1, "SYSTEM READY");
}

static void show_button(const char *name)
{
    if (name[0] == 'S') {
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
    button_t buttons[] = {
        { .pin = BUTTON_SET,  .name = "SET" },
        { .pin = BUTTON_UP,   .name = "UP" },
        { .pin = BUTTON_DOWN, .name = "DOWN" }
    };

    const size_t button_count =
        sizeof(buttons) / sizeof(buttons[0]);

    ESP_LOGI(TAG, "Starting hardware validation");

    // Inicializar actuadores en estado seguro.
    relay_init();
    led_init();

    // Inicializar LCD independiente.
    ESP_ERROR_CHECK(lcd1602_init());

    // Inicializar entradas.
    init_buttons(buttons, button_count);

    show_idle_screen();

    // Exigir SET liberado antes de permitir activar el relé.
    bool relay_armed = (buttons[0].stable_level == 1);

    ESP_LOGI(TAG, "LCD, buttons, relay and LED initialized");
    ESP_LOGI(TAG, "Hold SET to activate the relay");

    bool message_active = false;

    while (true) {
        TickType_t now = xTaskGetTickCount();
        bool any_pressed = false;

        for (size_t i = 0; i < button_count; i++) {
            int raw = gpio_get_level(buttons[i].pin);

            if (raw != buttons[i].last_raw_level) {
                buttons[i].last_raw_level = raw;
                buttons[i].last_change = now;
            }

            TickType_t elapsed = now - buttons[i].last_change;

            if (raw != buttons[i].stable_level &&
                elapsed >= pdMS_TO_TICKS(DEBOUNCE_MS)) {

                buttons[i].stable_level = raw;

                if (raw == 0) {
                    ESP_LOGI(TAG, "%s PRESIONADO", buttons[i].name);
                    show_button(buttons[i].name);
                    message_active = true;
                } else {
                    ESP_LOGI(TAG, "%s LIBERADO", buttons[i].name);
                }
            }

            if (buttons[i].stable_level == 0) {
                any_pressed = true;
            }
        }

        // LED de diagnóstico: acompaña al pulsador DOWN.
        bool down_pressed = (buttons[2].stable_level == 0);

        ESP_ERROR_CHECK(
            gpio_set_level(LED_DOWN_GPIO, down_pressed ? 1 : 0)
        );

        // Relé de diagnóstico: activo mientras SET está presionado.
        bool set_pressed = (buttons[0].stable_level == 0);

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
