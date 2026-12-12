#include "button_manager.h"

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define BUTTON_SET_GPIO  GPIO_NUM_15
#define BUTTON_UP_GPIO   GPIO_NUM_16
#define BUTTON_DOWN_GPIO GPIO_NUM_17

#define BUTTON_DEBOUNCE_MS 35

typedef struct {
    gpio_num_t pin;
    const char *name;
    int stable_level;
    int last_raw_level;
    TickType_t last_change;
} button_state_t;

static button_state_t s_buttons[BUTTON_ID_COUNT] = {
    {
        .pin = BUTTON_SET_GPIO,
        .name = "SET"
    },
    {
        .pin = BUTTON_UP_GPIO,
        .name = "UP"
    },
    {
        .pin = BUTTON_DOWN_GPIO,
        .name = "DOWN"
    }
};

esp_err_t button_manager_init(void)
{
    uint64_t pin_mask = 0;

    for (size_t i = 0; i < BUTTON_ID_COUNT; i++) {
        pin_mask |= (1ULL << s_buttons[i].pin);
    }

    gpio_config_t config = {
        .pin_bit_mask = pin_mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    esp_err_t err = gpio_config(&config);

    if (err != ESP_OK) {
        return err;
    }

    TickType_t now = xTaskGetTickCount();

    for (size_t i = 0; i < BUTTON_ID_COUNT; i++) {
        int level = gpio_get_level(s_buttons[i].pin);

        s_buttons[i].stable_level = level;
        s_buttons[i].last_raw_level = level;
        s_buttons[i].last_change = now;
    }

    return ESP_OK;
}

size_t button_manager_poll(
    button_event_t *events,
    size_t event_capacity
)
{
    size_t event_count = 0;
    TickType_t now = xTaskGetTickCount();

    for (size_t i = 0; i < BUTTON_ID_COUNT; i++) {
        button_state_t *button = &s_buttons[i];

        int raw_level = gpio_get_level(button->pin);

        if (raw_level != button->last_raw_level) {
            button->last_raw_level = raw_level;
            button->last_change = now;
        }

        TickType_t elapsed = now - button->last_change;

        bool debounce_elapsed =
            elapsed >= pdMS_TO_TICKS(BUTTON_DEBOUNCE_MS);

        if (raw_level != button->stable_level &&
            debounce_elapsed) {

            button->stable_level = raw_level;

            if (events != NULL &&
                event_count < event_capacity) {

                events[event_count].button = (button_id_t)i;

                events[event_count].type =
                    raw_level == 0
                        ? BUTTON_EVENT_PRESSED
                        : BUTTON_EVENT_RELEASED;

                event_count++;
            }
        }
    }

    return event_count;
}

bool button_manager_is_pressed(button_id_t button)
{
    if (button < 0 || button >= BUTTON_ID_COUNT) {
        return false;
    }

    return s_buttons[button].stable_level == 0;
}

const char *button_manager_name(button_id_t button)
{
    if (button < 0 || button >= BUTTON_ID_COUNT) {
        return "UNKNOWN";
    }

    return s_buttons[button].name;
}
