#include <limits.h>

#include "lib/graphics/canvas.h"
#include "unity.h"

static framebuffer_t framebuffer;
static canvas_t canvas;

void setUp(void)
{
    framebuffer_clear(&framebuffer);
    canvas_init(&canvas, &framebuffer);
}

void tearDown(void)
{
}

static unsigned count_pixels(void)
{
    unsigned pixels = 0;
    for (int y = 0; y < FRAMEBUFFER_HEIGHT; ++y) {
        for (int x = 0; x < FRAMEBUFFER_WIDTH; ++x) {
            if (framebuffer_get_pixel(&framebuffer, x, y)) {
                ++pixels;
            }
        }
    }
    return pixels;
}

static void test_framebuffer_uses_page_layout_and_preserves_adjacent_bits(void)
{
    framebuffer_set_pixel(&framebuffer, 0, 0, true);
    framebuffer_set_pixel(&framebuffer, 0, 7, true);
    framebuffer_set_pixel(&framebuffer, 0, 8, true);
    framebuffer_set_pixel(&framebuffer, 127, 63, true);

    const uint8_t *data = framebuffer_data(&framebuffer);
    TEST_ASSERT_EQUAL_UINT(1024, sizeof(framebuffer));
    TEST_ASSERT_EQUAL_UINT(1024, framebuffer_size(&framebuffer));
    TEST_ASSERT_EQUAL_HEX8(0x81U, data[0]);
    TEST_ASSERT_EQUAL_HEX8(0x01U, data[128]);
    TEST_ASSERT_EQUAL_HEX8(0x80U, data[1023]);

    framebuffer_set_pixel(&framebuffer, 0, 0, false);
    TEST_ASSERT_EQUAL_HEX8(0x80U, data[0]);
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 0, 7));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 0, 0));

    framebuffer_clear(&framebuffer);
    TEST_ASSERT_EQUAL_UINT(0, count_pixels());
}

static void test_invalid_pixels_do_not_modify_the_framebuffer(void)
{
    framebuffer_set_pixel(&framebuffer, -1, 0, true);
    framebuffer_set_pixel(&framebuffer, FRAMEBUFFER_WIDTH, 0, true);
    framebuffer_set_pixel(&framebuffer, 0, FRAMEBUFFER_HEIGHT, true);
    framebuffer_set_pixel(&framebuffer, 0, -1, true);
    framebuffer_set_pixel(&framebuffer, INT_MAX, INT_MIN, true);
    framebuffer_set_pixel(NULL, 0, 0, true);

    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, -1, 0));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 0, FRAMEBUFFER_HEIGHT));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(NULL, 0, 0));
    TEST_ASSERT_NULL(framebuffer_data(NULL));
    TEST_ASSERT_EQUAL_UINT(0, framebuffer_size(NULL));
    TEST_ASSERT_EQUAL_UINT(0, count_pixels());
}

static void test_line_clipping_preserves_raster_phase_and_handles_extreme_endpoints(void)
{
    canvas_line(&canvas, -2, 0, 5, 3, true);
    TEST_ASSERT_EQUAL_UINT(6, count_pixels());
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 0, 1));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 2, 2));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 2, 1));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 5, 3));

    canvas_line(&canvas, 5, 3, -2, 0, false);
    TEST_ASSERT_EQUAL_UINT(0, count_pixels());

    canvas_line(&canvas, INT_MIN, INT_MIN, INT_MAX, INT_MAX, true);
    TEST_ASSERT_EQUAL_UINT(FRAMEBUFFER_HEIGHT, count_pixels());
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 0, 0));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 63, 63));
    canvas_line(&canvas, INT_MAX, INT_MAX, INT_MIN, INT_MIN, false);
    canvas_line(&canvas, INT_MIN, INT_MAX, INT_MAX, INT_MIN, true);
    TEST_ASSERT_EQUAL_UINT(0, count_pixels());

    canvas_line(&canvas, 3, INT_MAX, 3, INT_MIN, true);
    TEST_ASSERT_EQUAL_UINT(FRAMEBUFFER_HEIGHT, count_pixels());
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 3, 63));
    canvas_line(&canvas, 3, 63, 3, 63, false);
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 3, 63));
}

static void test_rectangle_clipping_preserves_only_original_edges(void)
{
    canvas_rect(&canvas, -2, 1, 5, 3, true);
    TEST_ASSERT_EQUAL_UINT(7, count_pixels());
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 0, 1));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 2, 2));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 0, 2));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 0, 3));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 3, 3));

    canvas_rect(&canvas, -2, 1, 5, 3, false);
    canvas_rect(&canvas, 4, 6, INT_MAX, 3, true);
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 127, 6));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 127, 7));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 4, 7));

    framebuffer_clear(&framebuffer);
    canvas_rect(&canvas, 127, 63, 1, 1, true);
    TEST_ASSERT_EQUAL_UINT(1, count_pixels());
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 127, 63));
}

static void test_fill_rect_clips_extent_and_ignores_empty_rectangles(void)
{
    canvas_fill_rect(&canvas, 126, 62, INT_MAX, INT_MAX, true);
    TEST_ASSERT_EQUAL_UINT(4, count_pixels());
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 127, 63));

    canvas_fill_rect(&canvas, 126, 62, 2, 2, false);
    canvas_fill_rect(&canvas, INT_MIN, 0, INT_MAX, 1, true);
    canvas_fill_rect(&canvas, 0, 0, -1, 1, true);
    canvas_fill_rect(&canvas, 0, 0, 1, 0, true);
    TEST_ASSERT_EQUAL_UINT(0, count_pixels());

    canvas_fill_rect(&canvas, -1, -1, 2, 2, true);
    TEST_ASSERT_EQUAL_UINT(1, count_pixels());
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 0, 0));
}

static void test_text_is_spaced_clipped_and_transparent(void)
{
    canvas_text(&canvas, 0, 0, "A+", true);
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 1, 0));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 0, 0));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 5, 0));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 8, 1));

    framebuffer_clear(&framebuffer);
    canvas_text(&canvas, -6, -1, "A+", true);
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 2, 0));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 0, 0));
    canvas_char(&canvas, 127, 63, 'E', true);
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 127, 63));

    canvas_fill_rect(&canvas, 0, 10, 5, 7, true);
    canvas_char(&canvas, 0, 10, 'A', false);
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 1, 10));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 0, 10));

    framebuffer_clear(&framebuffer);
    canvas_char(&canvas, 0, 0, (char)0xff, true);
    canvas_char(&canvas, 0, 0, '?', false);
    canvas_text(&canvas, INT_MIN, 0, "A+", true);
    canvas_char(&canvas, INT_MAX, INT_MAX, 'A', true);
    TEST_ASSERT_EQUAL_UINT(0, count_pixels());
}

static void test_bitmap_validates_length_and_clips_byte_aligned_rows(void)
{
    const uint8_t bitmap[] = {0xa0U, 0xbfU, 0x01U, 0x7fU};
    TEST_ASSERT_FALSE(canvas_bitmap(&canvas, -1, 62, 10, 2, bitmap, sizeof(bitmap) - 1, true));
    TEST_ASSERT_FALSE(canvas_bitmap(&canvas, 0, 0, INT_MAX, INT_MAX, bitmap, sizeof(bitmap), true));
    TEST_ASSERT_FALSE(canvas_bitmap(&canvas, 0, 0, 0, 1, bitmap, sizeof(bitmap), true));
    TEST_ASSERT_FALSE(canvas_bitmap(&canvas, 0, 0, 1, 1, NULL, 0, true));
    TEST_ASSERT_TRUE(canvas_bitmap(&canvas, INT_MAX, 0, 10, 2, bitmap, sizeof(bitmap), true));
    TEST_ASSERT_EQUAL_UINT(0, count_pixels());

    canvas_pixel(&canvas, 8, 62, true);
    TEST_ASSERT_TRUE(canvas_bitmap(&canvas, -1, 62, 10, 2, bitmap, sizeof(bitmap), true));
    TEST_ASSERT_EQUAL_UINT(5, count_pixels());
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 1, 62));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 7, 62));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 6, 63));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 8, 63));
    TEST_ASSERT_TRUE(canvas_bitmap(&canvas, -1, 62, 10, 2, bitmap, sizeof(bitmap), false));
    TEST_ASSERT_EQUAL_UINT(1, count_pixels());
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 8, 62));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_framebuffer_uses_page_layout_and_preserves_adjacent_bits);
    RUN_TEST(test_invalid_pixels_do_not_modify_the_framebuffer);
    RUN_TEST(test_line_clipping_preserves_raster_phase_and_handles_extreme_endpoints);
    RUN_TEST(test_rectangle_clipping_preserves_only_original_edges);
    RUN_TEST(test_fill_rect_clips_extent_and_ignores_empty_rectangles);
    RUN_TEST(test_text_is_spaced_clipped_and_transparent);
    RUN_TEST(test_bitmap_validates_length_and_clips_byte_aligned_rows);
    return UNITY_END();
}
