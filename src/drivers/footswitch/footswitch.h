#ifndef FOOTSWITCH_H
#define FOOTSWITCH_H

#include <stdint.h>

#include "error_code.h"

/* Initialize before reading. Serialize calls within a task context.
 * Bit zero represents switch 1. Read updates the mask only on success. */
typedef struct {
    error_code_t (*init)(void);
    uint8_t switch_count;
    error_code_t (*read)(uint32_t *pressed_mask);
} footswitch_driver_t;

#endif /* FOOTSWITCH_H */
