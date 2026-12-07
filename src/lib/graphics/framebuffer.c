#include "framebuffer.h"

#include <string.h>

static bool pixel_is_in_bounds(int x, int y)
{
    return x >= 0 && x < FRAMEBUFFER_WIDTH && y >= 0 && y < FRAMEBUFFER_HEIGHT;
}

static size_t pixel_byte_index(int x, int y)
{
    return (size_t)((y / FRAMEBUFFER_PAGE_HEIGHT) * FRAMEBUFFER_WIDTH + x);
}

static uint8_t pixel_mask(int y)
{
    return (uint8_t)(1U << (y % FRAMEBUFFER_PAGE_HEIGHT));
}

void framebuffer_clear(framebuffer_t *framebuffer)
{
    if (framebuffer != NULL) {
        memset(framebuffer->pixels, 0, sizeof(framebuffer->pixels));
    }
}

void framebuffer_set_pixel(framebuffer_t *framebuffer, int x, int y, bool on)
{
    if (framebuffer == NULL || !pixel_is_in_bounds(x, y)) {
        return;
    }

    uint8_t *const byte = &framebuffer->pixels[pixel_byte_index(x, y)];
    const uint8_t mask = pixel_mask(y);
    if (on) {
        *byte |= mask;
    } else {
        *byte &= (uint8_t)~mask;
    }
}

bool framebuffer_get_pixel(const framebuffer_t *framebuffer, int x, int y)
{
    return framebuffer != NULL && pixel_is_in_bounds(x, y)
        && (framebuffer->pixels[pixel_byte_index(x, y)] & pixel_mask(y)) != 0U;
}

const uint8_t *framebuffer_data(const framebuffer_t *framebuffer)
{
    return framebuffer != NULL ? framebuffer->pixels : NULL;
}

size_t framebuffer_size(const framebuffer_t *framebuffer)
{
    return framebuffer != NULL ? sizeof(framebuffer->pixels) : 0U;
}
