#include "unity.h"

#include "board/board_config.h"
#include "drivers/rotary_encoder/rotary_encoder.h"
#include "hardware/gpio.h"
#include "pico/time.h"

#define PIN_MASK(pin) (UINT32_C(1) << (pin))
#define A_MASK PIN_MASK(BOARD_ENCODER_A_PIN)
#define B_MASK PIN_MASK(BOARD_ENCODER_B_PIN)
#define BUTTON_MASK PIN_MASK(BOARD_ENCODER_BUTTON_PIN)

static rotary_encoder_t encoder;
static uint32_t initialized_pins;
static uint32_t input_pins;
static uint32_t pullup_pins;
static uint32_t levels;
static uint64_t now_us;
static unsigned int rotation_calls;
static unsigned int switch_calls;
static int reported_direction;
static int32_t reported_count;

void gpio_init(uint pin)
{
    initialized_pins |= PIN_MASK(pin);
}

void gpio_set_dir(uint pin, bool out)
{
    TEST_ASSERT_FALSE(out);
    input_pins |= PIN_MASK(pin);
}

void gpio_pull_up(uint pin)
{
    pullup_pins |= PIN_MASK(pin);
}

bool gpio_get(uint pin)
{
    TEST_ASSERT_EQUAL_UINT(BOARD_ENCODER_BUTTON_PIN, pin);
    return (levels & PIN_MASK(pin)) != 0;
}

uint32_t gpio_get_all(void)
{
    return levels;
}

uint64_t time_us_64(void)
{
    return now_us;
}

static void on_rotation(int direction, int32_t count)
{
    ++rotation_calls;
    reported_direction = direction;
    reported_count = count;
}

static void on_switch(void)
{
    ++switch_calls;
}

static void sample_rotation(uint64_t time_us, uint32_t phases)
{
    now_us = time_us;
    levels = (levels & ~(A_MASK | B_MASK)) | phases;
    rotary_encoder_check_encoder(&encoder);
}

static void sample_switch(uint64_t time_us, bool pressed)
{
    now_us = time_us;
    levels = (levels & ~BUTTON_MASK) | (pressed ? 0 : BUTTON_MASK);
    rotary_encoder_check_switch(&encoder);
}

void setUp(void)
{
    initialized_pins = 0;
    input_pins = 0;
    pullup_pins = 0;
    levels = A_MASK | B_MASK | BUTTON_MASK;
    now_us = 0;
    rotation_calls = 0;
    switch_calls = 0;
    reported_direction = 0;
    reported_count = 0;
    rotary_encoder_init(&encoder, NULL);
}

void tearDown(void)
{
}

static void test_initializes_all_pins_with_pullups_and_resets_state(void)
{
    const uint32_t encoder_pins = PIN_MASK(27) | PIN_MASK(29) | PIN_MASK(5);
    TEST_ASSERT_EQUAL_HEX32(encoder_pins, initialized_pins);
    TEST_ASSERT_EQUAL_HEX32(encoder_pins, input_pins);
    TEST_ASSERT_EQUAL_HEX32(encoder_pins, pullup_pins);
    TEST_ASSERT_EQUAL_INT(0, rotary_encoder_get_direction(&encoder));
    TEST_ASSERT_EQUAL_INT32(0, rotary_encoder_get_count(&encoder));
}

static void test_both_directions_update_count_and_report_once(void)
{
    rotary_encoder_attach_rotary_callback(&encoder, on_rotation);
    rotary_encoder_set_count(&encoder, 7);

    sample_rotation(0, A_MASK | B_MASK);
    sample_rotation(1000, A_MASK);
    sample_rotation(2000, 0);
    sample_rotation(3000, 0);
    TEST_ASSERT_EQUAL_UINT(1, rotation_calls);
    TEST_ASSERT_EQUAL_INT(1, reported_direction);
    TEST_ASSERT_EQUAL_INT32(8, reported_count);
    TEST_ASSERT_EQUAL_INT32(8, rotary_encoder_get_count(&encoder));

    sample_rotation(4000, B_MASK);
    sample_rotation(5000, A_MASK | B_MASK);
    sample_rotation(6000, B_MASK);
    sample_rotation(7000, 0);
    TEST_ASSERT_EQUAL_UINT(2, rotation_calls);
    TEST_ASSERT_EQUAL_INT(-1, reported_direction);
    TEST_ASSERT_EQUAL_INT(-1, rotary_encoder_get_direction(&encoder));
    TEST_ASSERT_EQUAL_INT32(7, reported_count);
    TEST_ASSERT_EQUAL_INT32(7, rotary_encoder_get_count(&encoder));
    TEST_ASSERT_EQUAL_UINT(0, switch_calls);
}

static void test_ignores_initial_sample_simultaneous_changes_and_rapid_edges(void)
{
    rotary_encoder_attach_rotary_callback(&encoder, on_rotation);
    sample_rotation(0, 0);
    sample_rotation(1000, A_MASK | B_MASK);
    sample_rotation(2000, 0);
    sample_rotation(3000, A_MASK);
    sample_rotation(3999, 0);
    sample_rotation(4000, 0);
    TEST_ASSERT_EQUAL_UINT(0, rotation_calls);
    TEST_ASSERT_EQUAL_INT32(0, rotary_encoder_get_count(&encoder));
}

static void test_button_only_reports_a_debounced_release(void)
{
    rotary_encoder_attach_switch_callback(&encoder, on_switch);
    sample_switch(0, false);
    sample_switch(1000, true);
    sample_switch(2000, false);
    sample_switch(3000, true);
    sample_switch(102999, true);
    TEST_ASSERT_EQUAL_UINT(0, switch_calls);
    TEST_ASSERT_FALSE(rotary_encoder_is_switch_pressed(&encoder));
    sample_switch(103000, true);
    TEST_ASSERT_TRUE(rotary_encoder_is_switch_pressed(&encoder));
    sample_switch(110000, false);
    sample_switch(111000, true);
    sample_switch(120000, false);
    sample_switch(219999, false);
    TEST_ASSERT_EQUAL_UINT(0, switch_calls);
    TEST_ASSERT_TRUE(rotary_encoder_is_switch_pressed(&encoder));
    sample_switch(220000, false);
    TEST_ASSERT_FALSE(rotary_encoder_is_switch_pressed(&encoder));
    sample_switch(320000, false);
    TEST_ASSERT_EQUAL_UINT(1, switch_calls);
    TEST_ASSERT_EQUAL_UINT(0, rotation_calls);
    TEST_ASSERT_EQUAL_INT32(0, rotary_encoder_get_count(&encoder));
}

static void test_short_button_glitch_does_not_generate_release(void)
{
    rotary_encoder_attach_switch_callback(&encoder, on_switch);
    sample_switch(0, false);
    sample_switch(1000, true);
    sample_switch(100999, true);
    sample_switch(101000, false);
    sample_switch(201000, false);
    TEST_ASSERT_EQUAL_UINT(0, switch_calls);
}

static void test_independent_state_custom_thresholds_and_saturating_count(void)
{
    rotary_encoder_t second_encoder;
    const rotary_encoder_config_t config = {
        .rotary_debounce_us = 0,
        .switch_debounce_ms = 0,
    };
    rotary_encoder_init(&second_encoder, &config);
    rotary_encoder_set_count(&encoder, INT32_MAX);
    rotary_encoder_set_count(&second_encoder, INT32_MIN);

    sample_rotation(0, A_MASK);
    levels = BUTTON_MASK | B_MASK;
    rotary_encoder_check_encoder(&second_encoder);
    rotary_encoder_attach_switch_callback(&second_encoder, on_switch);
    rotary_encoder_check_switch(&second_encoder);

    sample_rotation(1000, 0);
    rotary_encoder_check_encoder(&second_encoder);
    TEST_ASSERT_EQUAL_INT32(INT32_MAX, rotary_encoder_get_count(&encoder));
    TEST_ASSERT_EQUAL_INT(1, rotary_encoder_get_direction(&encoder));
    TEST_ASSERT_EQUAL_INT32(INT32_MIN, rotary_encoder_get_count(&second_encoder));
    TEST_ASSERT_EQUAL_INT(-1, rotary_encoder_get_direction(&second_encoder));

    rotary_encoder_clear_count(&encoder);
    TEST_ASSERT_EQUAL_INT32(0, rotary_encoder_get_count(&encoder));
    TEST_ASSERT_EQUAL_INT(1, rotary_encoder_get_direction(&encoder));

    rotary_encoder_set_count(&second_encoder, 0);
    levels = B_MASK;
    rotary_encoder_check_switch(&second_encoder);
    rotary_encoder_check_encoder(&second_encoder);
    levels = BUTTON_MASK;
    rotary_encoder_check_switch(&second_encoder);
    rotary_encoder_check_encoder(&second_encoder);
    TEST_ASSERT_EQUAL_UINT(1, switch_calls);
    TEST_ASSERT_EQUAL_INT32(-1, rotary_encoder_get_count(&second_encoder));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_initializes_all_pins_with_pullups_and_resets_state);
    RUN_TEST(test_both_directions_update_count_and_report_once);
    RUN_TEST(test_ignores_initial_sample_simultaneous_changes_and_rapid_edges);
    RUN_TEST(test_button_only_reports_a_debounced_release);
    RUN_TEST(test_short_button_glitch_does_not_generate_release);
    RUN_TEST(test_independent_state_custom_thresholds_and_saturating_count);
    return UNITY_END();
}
