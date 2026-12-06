#include "lib/input/footswitch_debounce.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void expect_no_press(footswitch_debounce_t *state, bool pressed, unsigned count)
{
    for (unsigned i = 0U; i < count; ++i) {
        TEST_ASSERT_FALSE(footswitch_debounce_update(state, true, pressed));
    }
}

static void bounced_press_qualifies_only_after_four_stable_samples(void)
{
    footswitch_debounce_t state = {0};
    expect_no_press(&state, false, 4U);
    expect_no_press(&state, true, 3U);
    expect_no_press(&state, false, 1U);
    expect_no_press(&state, true, 3U);
    TEST_ASSERT_TRUE(footswitch_debounce_update(&state, true, true));
    expect_no_press(&state, true, 20U);
}

static void boot_held_switch_requires_stable_release(void)
{
    footswitch_debounce_t state = {0};
    expect_no_press(&state, true, 20U);
    expect_no_press(&state, false, 3U);
    expect_no_press(&state, true, 20U);
    expect_no_press(&state, false, 4U);
    expect_no_press(&state, true, 3U);
    TEST_ASSERT_TRUE(footswitch_debounce_update(&state, true, true));
}

static void read_error_interrupts_qualification_without_rearming(void)
{
    footswitch_debounce_t state = {0};
    expect_no_press(&state, false, 4U);
    expect_no_press(&state, true, 3U);
    TEST_ASSERT_FALSE(footswitch_debounce_update(&state, false, true));
    expect_no_press(&state, true, 3U);
    TEST_ASSERT_TRUE(footswitch_debounce_update(&state, true, true));

    expect_no_press(&state, false, 3U);
    TEST_ASSERT_FALSE(footswitch_debounce_update(&state, false, false));
    expect_no_press(&state, false, 3U);
    expect_no_press(&state, true, 8U);

    expect_no_press(&state, false, 4U);
    expect_no_press(&state, true, 3U);
    TEST_ASSERT_TRUE(footswitch_debounce_update(&state, true, true));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(bounced_press_qualifies_only_after_four_stable_samples);
    RUN_TEST(boot_held_switch_requires_stable_release);
    RUN_TEST(read_error_interrupts_qualification_without_rearming);
    return UNITY_END();
}
