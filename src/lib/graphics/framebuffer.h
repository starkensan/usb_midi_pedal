#ifndef LIB_GRAPHICS_FRAMEBUFFER_H
#define LIB_GRAPHICS_FRAMEBUFFER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FRAMEBUFFER_WIDTH 128
#define FRAMEBUFFER_HEIGHT 64
#define FRAMEBUFFER_PAGE_HEIGHT 8
#define FRAMEBUFFER_SIZE (FRAMEBUFFER_WIDTH * (FRAMEBUFFER_HEIGHT / FRAMEBUFFER_PAGE_HEIGHT))

typedef struct {
    uint8_t pixels[FRAMEBUFFER_SIZE];
} framebuffer_t;

void framebuffer_clear(framebuffer_t *framebuffer);
void framebuffer_set_pixel(framebuffer_t *framebuffer, int x, int y, bool on);
bool framebuffer_get_pixel(const framebuffer_t *framebuffer, int x, int y);

/* Page-major bytes. Within each byte the top pixel is the least significant bit. */
const uint8_t *framebuffer_data(const framebuffer_t *framebuffer);
size_t framebuffer_size(const framebuffer_t *framebuffer);

#endif /* LIB_GRAPHICS_FRAMEBUFFER_H */
