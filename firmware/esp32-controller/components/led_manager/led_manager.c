#include "led_manager.h"

#include "driver/gpio.h"
#include "esp_log.h"

#define LED_GPIO GPIO_NUM_18

#define LED_ON_LEVEL  1
#define LED_OFF_LEVEL 0

static const char *TAG = "LED_MANAGER";

static bool led_on = false;

esp_err_t led_manager_set(bool enabled)
{
    int level = enabled ? LED_ON_LEVEL : LED_OFF_LEVEL;

    esp_err_t err = gpio_set_level(LED_GPIO, level);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set LED GPIO: %s", esp_err_to_name(err));
        return err;
    }

    if (led_on != enabled) {
        led_on = enabled;
        ESP_LOGI(TAG, "LED: %s", led_on ? "ON" : "OFF");
    }

    return ESP_OK;
}

esp_err_t led_manager_init(void)
{
    gpio_config_t config = {
        .pin_bit_mask = (1ULL << LED_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    esp_err_t err = gpio_config(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure LED GPIO: %s", esp_err_to_name(err));
        return err;
    }

    led_on = false;

    return led_manager_set(false);
}

bool led_manager_get_state(void)
{
    return led_on;
}
