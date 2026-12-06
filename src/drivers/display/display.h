#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 128x64 framebuffer: eight pages of 128 bytes, least significant bit first.
 * Serialize calls. Setting operations do not report transfer failures. */
typedef struct
{
    bool (*init)(void);
    bool (*flush)(const uint8_t *data, size_t size);
    void (*set_power)(bool enabled);
    void (*set_contrast)(uint8_t contrast);
    void (*set_invert)(bool enabled);
} display_driver_t;

#endif /* DISPLAY_H */
