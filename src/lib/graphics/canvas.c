#include "canvas.h"

#include <limits.h>

enum {
    FONT_FIRST_CHARACTER = ' ',
    FONT_LAST_CHARACTER = '~',
};

/* Rows run top to bottom, with the left pixel in bit four. */
static const uint8_t font5x7[FONT_LAST_CHARACTER - FONT_FIRST_CHARACTER + 1][CANVAS_GLYPH_HEIGHT] = {
    [' ' - ' '] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    ['!' - ' '] = {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04},
    ['"' - ' '] = {0x0a, 0x0a, 0x0a, 0x00, 0x00, 0x00, 0x00},
    ['#' - ' '] = {0x0a, 0x0a, 0x1f, 0x0a, 0x1f, 0x0a, 0x0a},
    ['$' - ' '] = {0x04, 0x0f, 0x14, 0x0e, 0x05, 0x1e, 0x04},
    ['%' - ' '] = {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13},
    ['&' - ' '] = {0x0c, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0d},
    ['\'' - ' '] = {0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00},
    ['(' - ' '] = {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02},
    [')' - ' '] = {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08},
    ['*' - ' '] = {0x00, 0x04, 0x15, 0x0e, 0x15, 0x04, 0x00},
    ['+' - ' '] = {0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00},
    [',' - ' '] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x08},
    ['-' - ' '] = {0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00},
    ['.' - ' '] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04},
    ['/' - ' '] = {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10},
    ['0' - ' '] = {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e},
    ['1' - ' '] = {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e},
    ['2' - ' '] = {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f},
    ['3' - ' '] = {0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e},
    ['4' - ' '] = {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02},
    ['5' - ' '] = {0x1f, 0x10, 0x10, 0x1e, 0x01, 0x01, 0x1e},
    ['6' - ' '] = {0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e},
    ['7' - ' '] = {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    ['8' - ' '] = {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e},
    ['9' - ' '] = {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c},
    [':' - ' '] = {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00},
    [';' - ' '] = {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x08},
    ['<' - ' '] = {0x01, 0x02, 0x04, 0x08, 0x04, 0x02, 0x01},
    ['=' - ' '] = {0x00, 0x00, 0x1f, 0x00, 0x1f, 0x00, 0x00},
    ['>' - ' '] = {0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10},
    ['?' - ' '] = {0x0e, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04},
    ['@' - ' '] = {0x0e, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0e},
    ['A' - ' '] = {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},
    ['B' - ' '] = {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e},
    ['C' - ' '] = {0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e},
    ['D' - ' '] = {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e},
    ['E' - ' '] = {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f},
    ['F' - ' '] = {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10},
    ['G' - ' '] = {0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f},
    ['H' - ' '] = {0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},
    ['I' - ' '] = {0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e},
    ['J' - ' '] = {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0c},
    ['K' - ' '] = {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
    ['L' - ' '] = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f},
    ['M' - ' '] = {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11},
    ['N' - ' '] = {0x11, 0x19, 0x19, 0x15, 0x13, 0x13, 0x11},
    ['O' - ' '] = {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
    ['P' - ' '] = {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10},
    ['Q' - ' '] = {0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d},
    ['R' - ' '] = {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11},
    ['S' - ' '] = {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e},
    ['T' - ' '] = {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    ['U' - ' '] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
    ['V' - ' '] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04},
    ['W' - ' '] = {0x11, 0x11, 0x11, 0x15, 0x15, 0x1b, 0x11},
    ['X' - ' '] = {0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11},
    ['Y' - ' '] = {0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04},
    ['Z' - ' '] = {0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f},
    ['[' - ' '] = {0x0e, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0e},
    ['\\' - ' '] = {0x10, 0x10, 0x08, 0x04, 0x02, 0x01, 0x01},
    [']' - ' '] = {0x0e, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0e},
    ['^' - ' '] = {0x04, 0x0a, 0x11, 0x00, 0x00, 0x00, 0x00},
    ['_' - ' '] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1f},
    [0x60 - ' '] = {0x08, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00},
    ['a' - ' '] = {0x00, 0x00, 0x0e, 0x01, 0x0f, 0x11, 0x0f},
    ['b' - ' '] = {0x10, 0x10, 0x1e, 0x11, 0x11, 0x11, 0x1e},
    ['c' - ' '] = {0x00, 0x00, 0x0e, 0x11, 0x10, 0x11, 0x0e},
    ['d' - ' '] = {0x01, 0x01, 0x0f, 0x11, 0x11, 0x11, 0x0f},
    ['e' - ' '] = {0x00, 0x00, 0x0e, 0x11, 0x1f, 0x10, 0x0e},
    ['f' - ' '] = {0x06, 0x09, 0x08, 0x1c, 0x08, 0x08, 0x08},
    ['g' - ' '] = {0x00, 0x00, 0x0f, 0x11, 0x0f, 0x01, 0x0e},
    ['h' - ' '] = {0x10, 0x10, 0x1e, 0x11, 0x11, 0x11, 0x11},
    ['i' - ' '] = {0x04, 0x00, 0x0c, 0x04, 0x04, 0x04, 0x0e},
    ['j' - ' '] = {0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0c},
    ['k' - ' '] = {0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12},
    ['l' - ' '] = {0x0c, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e},
    ['m' - ' '] = {0x00, 0x00, 0x1a, 0x15, 0x15, 0x15, 0x15},
    ['n' - ' '] = {0x00, 0x00, 0x1e, 0x11, 0x11, 0x11, 0x11},
    ['o' - ' '] = {0x00, 0x00, 0x0e, 0x11, 0x11, 0x11, 0x0e},
    ['p' - ' '] = {0x00, 0x00, 0x1e, 0x11, 0x1e, 0x10, 0x10},
    ['q' - ' '] = {0x00, 0x00, 0x0f, 0x11, 0x0f, 0x01, 0x01},
    ['r' - ' '] = {0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10},
    ['s' - ' '] = {0x00, 0x00, 0x0f, 0x10, 0x0e, 0x01, 0x1e},
    ['t' - ' '] = {0x08, 0x08, 0x1e, 0x08, 0x08, 0x09, 0x06},
    ['u' - ' '] = {0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0d},
    ['v' - ' '] = {0x00, 0x00, 0x11, 0x11, 0x11, 0x0a, 0x04},
    ['w' - ' '] = {0x00, 0x00, 0x11, 0x11, 0x15, 0x15, 0x0a},
    ['x' - ' '] = {0x00, 0x00, 0x11, 0x0a, 0x04, 0x0a, 0x11},
    ['y' - ' '] = {0x00, 0x00, 0x11, 0x11, 0x0f, 0x01, 0x0e},
    ['z' - ' '] = {0x00, 0x00, 0x1f, 0x02, 0x04, 0x08, 0x1f},
    ['{' - ' '] = {0x06, 0x04, 0x04, 0x08, 0x04, 0x04, 0x06},
    ['|' - ' '] = {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    ['}' - ' '] = {0x0c, 0x04, 0x04, 0x02, 0x04, 0x04, 0x0c},
    ['~' - ' '] = {0x00, 0x00, 0x09, 0x16, 0x00, 0x00, 0x00},
};

_Static_assert(INT_MIN >= INT32_MIN && INT_MAX <= INT32_MAX,
               "canvas coordinate math supports signed integers up to 32 bits");

typedef struct {
    int left;
    int top;
    int right;
    int bottom;
} clipped_rect_t;

static bool canvas_has_framebuffer(const canvas_t *canvas)
{
    return canvas != NULL && canvas->framebuffer != NULL;
}

static bool clip_rect(int x, int y, int width, int height, clipped_rect_t *result)
{
    const int64_t right = (int64_t)x + width;
    const int64_t bottom = (int64_t)y + height;
    if (width <= 0 || height <= 0 || right <= 0 || bottom <= 0
        || x >= FRAMEBUFFER_WIDTH || y >= FRAMEBUFFER_HEIGHT) {
        return false;
    }

    result->left = x < 0 ? 0 : x;
    result->top = y < 0 ? 0 : y;
    result->right = right > FRAMEBUFFER_WIDTH ? FRAMEBUFFER_WIDTH : (int)right;
    result->bottom = bottom > FRAMEBUFFER_HEIGHT ? FRAMEBUFFER_HEIGHT : (int)bottom;
    return true;
}

static uint64_t coordinate_span(int first, int last)
{
    const int64_t difference = (int64_t)last - first;
    return (uint64_t)(difference < 0 ? -difference : difference);
}

void canvas_init(canvas_t *canvas, framebuffer_t *framebuffer)
{
    if (canvas != NULL) {
        canvas->framebuffer = framebuffer;
    }
}

void canvas_pixel(canvas_t *canvas, int x, int y, bool on)
{
    if (canvas != NULL) {
        framebuffer_set_pixel(canvas->framebuffer, x, y, on);
    }
}

void canvas_line(canvas_t *canvas, int x0, int y0, int x1, int y1, bool on)
{
    if (!canvas_has_framebuffer(canvas)) {
        return;
    }

    const uint64_t x_span = coordinate_span(x0, x1);
    const uint64_t y_span = coordinate_span(y0, y1);
    const bool steep = y_span > x_span;
    const int major0 = steep ? y0 : x0;
    const int major1 = steep ? y1 : x1;
    const int minor0 = steep ? x0 : y0;
    const int minor1 = steep ? x1 : y1;
    const bool forward = major0 <= major1;
    const int major_start = forward ? major0 : major1;
    const int major_end = forward ? major1 : major0;
    const int minor_start = forward ? minor0 : minor1;
    const int minor_end = forward ? minor1 : minor0;
    const int major_limit = steep ? FRAMEBUFFER_HEIGHT : FRAMEBUFFER_WIDTH;
    if (major_end < 0 || major_start >= major_limit) {
        return;
    }

    const uint64_t major_span = steep ? y_span : x_span;
    const uint64_t minor_span = steep ? x_span : y_span;
    if (major_span == 0U) {
        canvas_pixel(canvas, x0, y0, on);
        return;
    }

    const int first_visible = major_start < 0 ? 0 : major_start;
    const int last_visible = major_end >= major_limit ? major_limit - 1 : major_end;
    const uint64_t skipped = (uint64_t)((int64_t)first_visible - major_start);
    const int minor_step = minor_start <= minor_end ? 1 : -1;

    /* Seed the Bresenham accumulator at the first visible major coordinate. */
    const uint64_t phase = skipped * minor_span + major_span / 2U;
    int64_t minor = minor_start + minor_step * (int64_t)(phase / major_span);
    uint64_t remainder = phase % major_span;
    for (int major = first_visible; major <= last_visible; ++major) {
        const int x = steep ? (int)minor : major;
        const int y = steep ? major : (int)minor;
        framebuffer_set_pixel(canvas->framebuffer, x, y, on);
        remainder += minor_span;
        if (remainder >= major_span) {
            remainder -= major_span;
            minor += minor_step;
        }
    }
}

void canvas_rect(canvas_t *canvas, int x, int y, int width, int height, bool on)
{
    clipped_rect_t visible;
    if (!canvas_has_framebuffer(canvas) || !clip_rect(x, y, width, height, &visible)) {
        return;
    }

    const int64_t right = (int64_t)x + width - 1;
    const int64_t bottom = (int64_t)y + height - 1;
    if (y == visible.top) {
        canvas_line(canvas, visible.left, y, visible.right - 1, y, on);
    }
    if (bottom == visible.bottom - 1 && bottom != y) {
        canvas_line(canvas, visible.left, (int)bottom, visible.right - 1, (int)bottom, on);
    }
    if (x == visible.left) {
        canvas_line(canvas, x, visible.top, x, visible.bottom - 1, on);
    }
    if (right == visible.right - 1 && right != x) {
        canvas_line(canvas, (int)right, visible.top, (int)right, visible.bottom - 1, on);
    }
}

void canvas_fill_rect(canvas_t *canvas, int x, int y, int width, int height, bool on)
{
    clipped_rect_t visible;
    if (!canvas_has_framebuffer(canvas) || !clip_rect(x, y, width, height, &visible)) {
        return;
    }

    for (int row = visible.top; row < visible.bottom; ++row) {
        for (int column = visible.left; column < visible.right; ++column) {
            framebuffer_set_pixel(canvas->framebuffer, column, row, on);
        }
    }
}

void canvas_char(canvas_t *canvas, int x, int y, char character, bool on)
{
    clipped_rect_t visible;
    if (!canvas_has_framebuffer(canvas)
        || !clip_rect(x, y, CANVAS_GLYPH_WIDTH, CANVAS_GLYPH_HEIGHT, &visible)) {
        return;
    }

    const unsigned char code = (unsigned char)character;
    const int glyph = code >= FONT_FIRST_CHARACTER && code <= FONT_LAST_CHARACTER ? code : '?';
    const uint8_t *const glyph_rows = font5x7[glyph - FONT_FIRST_CHARACTER];
    for (int row = visible.top; row < visible.bottom; ++row) {
        const uint8_t bits = glyph_rows[row - y];
        for (int column = visible.left; column < visible.right; ++column) {
            const unsigned int mask = 1U << (CANVAS_GLYPH_WIDTH - 1 - (column - x));
            if ((bits & mask) != 0U) {
                framebuffer_set_pixel(canvas->framebuffer, column, row, on);
            }
        }
    }
}

void canvas_text(canvas_t *canvas, int x, int y, const char *text, bool on)
{
    if (!canvas_has_framebuffer(canvas) || text == NULL
        || y <= -CANVAS_GLYPH_HEIGHT || y >= FRAMEBUFFER_HEIGHT) {
        return;
    }

    int64_t pen = x;
    while (pen < FRAMEBUFFER_WIDTH && *text != '\0') {
        if (pen > -CANVAS_GLYPH_WIDTH) {
            canvas_char(canvas, (int)pen, y, *text, on);
        }
        pen += CANVAS_CHAR_WIDTH;
        ++text;
    }
}

bool canvas_bitmap(canvas_t *canvas, int x, int y, int width, int height,
                   const uint8_t *data, size_t size, bool on)
{
    if (!canvas_has_framebuffer(canvas) || data == NULL || width <= 0 || height <= 0) {
        return false;
    }

    const size_t stride = ((size_t)width + 7U) / 8U;
    if ((size_t)height > SIZE_MAX / stride || size < stride * (size_t)height) {
        return false;
    }

    clipped_rect_t visible;
    if (!clip_rect(x, y, width, height, &visible)) {
        return true;
    }

    for (int row = visible.top; row < visible.bottom; ++row) {
        const size_t source_y = (size_t)((int64_t)row - y);
        const uint8_t *const source_row = data + source_y * stride;
        for (int column = visible.left; column < visible.right; ++column) {
            const size_t source_x = (size_t)((int64_t)column - x);
            const unsigned int mask = 0x80U >> (source_x % 8U);
            if ((source_row[source_x / 8U] & mask) != 0U) {
                framebuffer_set_pixel(canvas->framebuffer, column, row, on);
            }
        }
    }
    return true;
}
