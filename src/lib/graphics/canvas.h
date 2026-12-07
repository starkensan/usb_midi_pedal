#ifndef LIB_GRAPHICS_CANVAS_H
#define LIB_GRAPHICS_CANVAS_H

#include "framebuffer.h"

#define CANVAS_GLYPH_WIDTH 5
#define CANVAS_GLYPH_HEIGHT 7
#define CANVAS_CHAR_WIDTH 6
#define CANVAS_CHAR_HEIGHT 8

typedef struct {
    framebuffer_t *framebuffer;
} canvas_t;

/* The caller owns the framebuffer and keeps it valid while drawing. */
void canvas_init(canvas_t *canvas, framebuffer_t *framebuffer);
void canvas_pixel(canvas_t *canvas, int x, int y, bool on);
void canvas_line(canvas_t *canvas, int x0, int y0, int x1, int y1, bool on);
void canvas_rect(canvas_t *canvas, int x, int y, int width, int height, bool on);
void canvas_fill_rect(canvas_t *canvas, int x, int y, int width, int height, bool on);

/* Printable ASCII with transparent glyph backgrounds. Other bytes draw '?'. */
void canvas_char(canvas_t *canvas, int x, int y, char character, bool on);
void canvas_text(canvas_t *canvas, int x, int y, const char *text, bool on);

/* A row-major 1-bit mask with each row byte-aligned and its left pixel MSB first.
 * One-bits set or clear the destination according to on. Zero-bits leave it alone.
 * Invalid inputs return false without drawing. A valid offscreen bitmap returns true. */
bool canvas_bitmap(canvas_t *canvas, int x, int y, int width, int height,
                   const uint8_t *data, size_t size, bool on);

#endif /* LIB_GRAPHICS_CANVAS_H */
