#ifndef RELAY_MANAGER_H
#define RELAY_MANAGER_H

#include <stdbool.h>
#include "esp_err.h"

esp_err_t relay_manager_init(void);
esp_err_t relay_manager_set(bool enabled);
bool relay_manager_get_state(void);

#endif
