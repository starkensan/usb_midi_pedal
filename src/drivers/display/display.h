#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 128x64 framebuffer: eight pages of 128 bytes, least significant bit first.
 * Operations are synchronous and return true on success. Serialize calls. */
typedef struct
{
    bool (*init)(void);
    bool (*flush)(const uint8_t *data, size_t size);
    bool (*set_power)(bool enabled);
    bool (*set_contrast)(uint8_t contrast);
    bool (*set_invert)(bool enabled);
} display_driver_t;

#endif /* DISPLAY_H */
