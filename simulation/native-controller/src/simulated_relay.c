#include "simulated_relay.h"

#include <stddef.h>

void simulated_relay_init(simulated_relay_t *relay)
{
    if (relay == NULL) {
        return;
    }

    relay->available = true;
    relay->relay_on = false;
}

bool simulated_relay_write(
    void *context,
    bool relay_on
)
{
    if (context == NULL) {
        return false;
    }

    simulated_relay_t *relay = context;

    if (!relay->available) {
        return false;
    }

    relay->relay_on = relay_on;
    return true;
}
