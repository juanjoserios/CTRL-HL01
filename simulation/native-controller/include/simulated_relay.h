#ifndef SIMULATED_RELAY_H
#define SIMULATED_RELAY_H

#include <stdbool.h>

typedef struct {
    bool available;
    bool relay_on;
} simulated_relay_t;

void simulated_relay_init(simulated_relay_t *relay);

bool simulated_relay_write(
    void *context,
    bool relay_on
);

#endif
