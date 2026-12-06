#ifndef EXPRESSION_H
#define EXPRESSION_H

#include <stdint.h>

#include "error_code.h"

/* Initialize before reading. Serialize calls within a task context.
 * Read updates the nonnegative ADC input voltage in microvolts on success.
 * ERROR_CODE_NOT_READY indicates that a fresh sample is unavailable. */
typedef struct {
    error_code_t (*init)(void);
    error_code_t (*read)(uint32_t *sample_uv);
} expression_driver_t;

#endif /* EXPRESSION_H */
