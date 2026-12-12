#ifndef BUTTON_MANAGER_H
#define BUTTON_MANAGER_H

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

typedef enum {
    BUTTON_ID_SET = 0,
    BUTTON_ID_UP,
    BUTTON_ID_DOWN,
    BUTTON_ID_COUNT
} button_id_t;

typedef enum {
    BUTTON_EVENT_PRESSED = 0,
    BUTTON_EVENT_RELEASED
} button_event_type_t;

typedef struct {
    button_id_t button;
    button_event_type_t type;
} button_event_t;

esp_err_t button_manager_init(void);

size_t button_manager_poll(
    button_event_t *events,
    size_t event_capacity
);

bool button_manager_is_pressed(button_id_t button);

const char *button_manager_name(button_id_t button);

#endif
