#ifndef MOCK_FREERTOS_H
#define MOCK_FREERTOS_H

#include <stdint.h>

typedef uint32_t TickType_t;

/* Test environment: one tick represents one millisecond. */
#define pdMS_TO_TICKS(milliseconds) \
    ((TickType_t)(milliseconds))

#endif
