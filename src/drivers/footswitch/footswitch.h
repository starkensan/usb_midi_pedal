#ifndef FOOTSWITCH_H
#define FOOTSWITCH_H

#include <stdbool.h>
#include <stdint.h>

#include "error_code.h"

/* Initialize before reading. Serialize calls within a task context.
 * Bit zero represents switch 1. Read updates the mask only on success. */
typedef struct {
    error_code_t (*init)(void);
    uint8_t switch_count;
    error_code_t (*read)(uint32_t *pressed_mask);
} footswitch_driver_t;


/* Initialize MCP23017 footswitch inputs. The shared I2C1 bus must be initialized first. */
bool footswitch_init(void);

/* Read GPA0..GPA5, normalized to pressed=1. Upper two bits are always zero. */
bool footswitch_read(uint8_t *pressed_mask);

#endif /* FOOTSWITCH_H */
