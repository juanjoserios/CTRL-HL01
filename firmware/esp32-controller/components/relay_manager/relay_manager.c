#include "relay_manager.h"

#include "driver/gpio.h"
#include "esp_log.h"

#define RELAY_GPIO GPIO_NUM_4

#define RELAY_ON_LEVEL  1
#define RELAY_OFF_LEVEL 0

static const char *TAG = "RELAY_MANAGER";

static bool relay_on = false;

esp_err_t relay_manager_set(bool enabled)
{
    int level = enabled ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL;

    esp_err_t err = gpio_set_level(RELAY_GPIO, level);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set relay GPIO: %s", esp_err_to_name(err));
        return err;
    }

    if (relay_on != enabled) {
        relay_on = enabled;
        ESP_LOGI(TAG, "RELAY: %s", relay_on ? "ON" : "OFF");
    }

    return ESP_OK;
}

esp_err_t relay_manager_init(void)
{
    gpio_config_t config = {
        .pin_bit_mask = (1ULL << RELAY_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    esp_err_t err = gpio_config(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure relay GPIO: %s", esp_err_to_name(err));
        return err;
    }

    relay_on = false;

    // Estado seguro obligatorio durante la inicialización.
    return relay_manager_set(false);
}

bool relay_manager_get_state(void)
{
    return relay_on;
}
