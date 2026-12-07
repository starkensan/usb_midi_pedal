#include "app/app_controller/settings_manager.h"

#include <stddef.h>

#include "unity.h"

static settings_manager_t manager;
static pedal_settings_t stored;
static error_code_t save_result;
static unsigned save_calls;

static error_code_t save_settings(void *context, const pedal_settings_t *settings)
{
    ++save_calls;
    if (save_result == ERROR_CODE_OK) {
        *(pedal_settings_t *)context = *settings;
    }
    return save_result;
}

void setUp(void)
{
    stored = *pedal_settings_defaults();
    save_result = ERROR_CODE_OK;
    save_calls = 0;
    settings_manager_init(&manager, &stored, save_settings, &stored);
}

void tearDown(void)
{
}

static void test_init_loads_valid_settings_and_uses_defaults_for_invalid_data(void)
{
    stored.device.midi_channel = 16U;
    stored.presets[9].initial_program = 23U;
    settings_manager_init(&manager, &stored, save_settings, &stored);
    TEST_ASSERT_EQUAL_UINT8(16U, settings_manager_get_draft(&manager)->device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(23U, settings_manager_get_committed(&manager)->presets[9].initial_program);

    stored.presets[9].expression_adc_max_uv = 0U;
    settings_manager_init(&manager, &stored, save_settings, &stored);
    const pedal_settings_t *committed = settings_manager_get_committed(&manager);
    TEST_ASSERT_TRUE(pedal_settings_is_valid(committed));
    TEST_ASSERT_EQUAL_UINT8(1U, committed->device.midi_channel);
    TEST_ASSERT_EQUAL_UINT32(4094000U, committed->presets[9].expression_adc_max_uv);
    TEST_ASSERT_EQUAL_UINT(0U, save_calls);
}

static void test_invalid_edits_leave_draft_intact(void)
{
    const device_settings_t invalid_channel = {.midi_channel = 17U, .output = MIDI_OUTPUT_USB};
    const device_settings_t invalid_output = {.midi_channel = 1U, .output = (midi_output_t)-1};
    preset_t preset = stored.presets[0];
    TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, settings_manager_set_device(&manager, &invalid_channel));
    TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, settings_manager_set_device(&manager, &invalid_output));
    TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, settings_manager_set_preset(&manager, 0U, &preset));
    TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, settings_manager_set_preset(&manager, 11U, &preset));
    preset.switches[5].action = (footswitch_action_t)-1;
    TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, settings_manager_set_preset(&manager, 10U, &preset));
    preset = stored.presets[0];
    preset.expression_min = 100U;
    preset.expression_max = 99U;
    TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, settings_manager_set_preset(&manager, 10U, &preset));
    TEST_ASSERT_EQUAL_UINT8(1U, settings_manager_get_draft(&manager)->device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(127U, settings_manager_get_draft(&manager)->presets[9].expression_max);
}

static void test_save_failure_retains_both_copies_and_retry_commits_edits(void)
{
    const device_settings_t device = {.midi_channel = 16U, .output = MIDI_OUTPUT_BOTH};
    preset_t preset = stored.presets[0];
    preset.initial_program = 127U;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_manager_set_device(&manager, &device));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_manager_set_preset(&manager, 10U, &preset));
    TEST_ASSERT_EQUAL_UINT(0U, save_calls);

    save_result = ERROR_CODE_STORAGE;
    TEST_ASSERT_EQUAL(ERROR_CODE_STORAGE, settings_manager_save(&manager));
    TEST_ASSERT_EQUAL_UINT8(1U, stored.device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(1U, settings_manager_get_committed(&manager)->device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(127U, settings_manager_get_draft(&manager)->presets[9].initial_program);

    save_result = ERROR_CODE_OK;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_manager_save(&manager));
    TEST_ASSERT_EQUAL_UINT8(16U, stored.device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(127U, settings_manager_get_committed(&manager)->presets[9].initial_program);
    TEST_ASSERT_EQUAL_UINT8(0U, settings_manager_get_committed(&manager)->presets[0].initial_program);

    preset.initial_program = 12U;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_manager_set_preset(&manager, 10U, &preset));
    settings_manager_discard(&manager);
    TEST_ASSERT_EQUAL_UINT8(127U, settings_manager_get_draft(&manager)->presets[9].initial_program);
    TEST_ASSERT_EQUAL_UINT(2U, save_calls);
}

static void test_factory_reset_only_changes_settings_after_successful_save(void)
{
    stored.device.midi_channel = 3U;
    stored.presets[9].initial_program = 10U;
    settings_manager_init(&manager, &stored, save_settings, &stored);
    const device_settings_t device = {.midi_channel = 7U, .output = MIDI_OUTPUT_DIN};
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_manager_set_device(&manager, &device));

    save_result = ERROR_CODE_STORAGE;
    TEST_ASSERT_EQUAL(ERROR_CODE_STORAGE, settings_manager_factory_reset(&manager));
    TEST_ASSERT_EQUAL_UINT8(3U, settings_manager_get_committed(&manager)->device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(7U, settings_manager_get_draft(&manager)->device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(10U, stored.presets[9].initial_program);

    save_result = ERROR_CODE_OK;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_manager_factory_reset(&manager));
    TEST_ASSERT_EQUAL_UINT8(1U, settings_manager_get_committed(&manager)->device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(1U, settings_manager_get_draft(&manager)->device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(0U, stored.presets[9].initial_program);
}

static void test_save_requires_a_backend(void)
{
    settings_manager_init(&manager, NULL, NULL, NULL);
    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, settings_manager_save(&manager));
    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, settings_manager_factory_reset(&manager));
    TEST_ASSERT_EQUAL_UINT8(1U, settings_manager_get_committed(&manager)->device.midi_channel);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_loads_valid_settings_and_uses_defaults_for_invalid_data);
    RUN_TEST(test_invalid_edits_leave_draft_intact);
    RUN_TEST(test_save_failure_retains_both_copies_and_retry_commits_edits);
    RUN_TEST(test_factory_reset_only_changes_settings_after_successful_save);
    RUN_TEST(test_save_requires_a_backend);
    return UNITY_END();
}
