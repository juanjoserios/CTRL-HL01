#ifndef LED_MANAGER_H
#define LED_MANAGER_H

#include <stdbool.h>
#include "esp_err.h"

esp_err_t led_manager_init(void);
esp_err_t led_manager_set(bool enabled);
bool led_manager_get_state(void);

#endif
