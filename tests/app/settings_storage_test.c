#include "app/settings_storage/settings_storage.h"

#include <string.h>

#include "unity.h"

enum {
    SLOT_SIZE = FLASH_STORAGE_SECTOR_SIZE,
    PAGE_SIZE = FLASH_STORAGE_PAGE_SIZE,
    REGION_SIZE = 2 * SLOT_SIZE,
    HEADER_SIZE = 16,
    PAYLOAD_SIZE = 362,
    PRESET_SIZE = 36,
    MARKER_OFFSET = 2 * PAGE_SIZE,
};

static settings_storage_t storage;
static flash_storage_t flash;
static uint8_t contents[REGION_SIZE];
static unsigned erase_count;
static size_t last_erase_offset;
static int unreadable_slot;
static bool fail_erase;
static size_t failing_write_offset;
static size_t bytes_written_before_failure;
static bool fail_read_after_marker;

void setUp(void)
{
    flash = (flash_storage_t){.capacity = REGION_SIZE, .initialized = true};
    memset(contents, 0xff, sizeof(contents));
    erase_count = 0U;
    last_erase_offset = SIZE_MAX;
    unreadable_slot = -1;
    fail_erase = false;
    failing_write_offset = SIZE_MAX;
    bytes_written_before_failure = 0U;
    fail_read_after_marker = false;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_init(&storage, &flash));
}

void tearDown(void)
{
}

size_t flash_storage_capacity(const flash_storage_t *device)
{
    return (device != NULL && device->initialized) ? device->capacity : 0U;
}

static void assert_flash_range(const flash_storage_t *device, size_t offset, size_t length)
{
    TEST_ASSERT_EQUAL_PTR(&flash, device);
    TEST_ASSERT_TRUE(length > 0U);
    TEST_ASSERT_TRUE(offset < sizeof(contents));
    TEST_ASSERT_TRUE(length <= sizeof(contents) - offset);
    TEST_ASSERT_TRUE(offset + length <= device->capacity);
}

bool flash_storage_read(const flash_storage_t *device, size_t offset, void *dst, size_t length)
{
    assert_flash_range(device, offset, length);
    if ((int)(offset / SLOT_SIZE) == unreadable_slot) {
        return false;
    }

    memcpy(dst, &contents[offset], length);
    return true;
}

bool flash_storage_erase(const flash_storage_t *device, size_t offset, size_t length)
{
    assert_flash_range(device, offset, length);
    TEST_ASSERT_EQUAL_UINT(SLOT_SIZE, length);
    TEST_ASSERT_EQUAL_UINT(0U, offset % SLOT_SIZE);
    ++erase_count;
    last_erase_offset = offset;
    if (fail_erase) {
        return false;
    }

    memset(&contents[offset], 0xff, length);
    return true;
}

bool flash_storage_write(const flash_storage_t *device, size_t offset, const uint8_t *src, size_t length)
{
    assert_flash_range(device, offset, length);
    TEST_ASSERT_EQUAL_UINT(0U, offset % PAGE_SIZE);
    TEST_ASSERT_EQUAL_UINT(0U, length % PAGE_SIZE);
    TEST_ASSERT_EQUAL_UINT(last_erase_offset, offset / SLOT_SIZE * SLOT_SIZE);
    const bool fail = offset == failing_write_offset;
    const size_t programmed = fail ? bytes_written_before_failure : length;
    TEST_ASSERT_TRUE(programmed <= length);

    for (size_t i = 0; i < programmed; ++i) {
        TEST_ASSERT_EQUAL_HEX8(src[i], contents[offset + i] & src[i]);
        contents[offset + i] &= src[i];
    }

    if (fail_read_after_marker && offset % SLOT_SIZE == MARKER_OFFSET) {
        unreadable_slot = (int)(offset / SLOT_SIZE);
    }

    return !fail;
}

static void write_u32_le(uint8_t *out, uint32_t value)
{
    for (unsigned i = 0; i < 4U; ++i) {
        out[i] = (uint8_t)(value >> (8U * i));
    }
}

static uint32_t crc_step(uint32_t crc, uint8_t byte)
{
    crc ^= byte;
    for (unsigned bit = 0; bit < 8U; ++bit) {
        crc = (crc & 1U) ? (crc >> 1U) ^ UINT32_C(0xedb88320) : crc >> 1U;
    }

    return crc;
}

static void refresh_crc(uint8_t *slot)
{
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < 12U; ++i) {
        crc = crc_step(crc, slot[i]);
    }
    for (size_t i = 0; i < PAYLOAD_SIZE; ++i) {
        crc = crc_step(crc, slot[HEADER_SIZE + i]);
    }
    write_u32_le(&slot[12], ~crc);
}

static void seed_default_record(size_t offset, uint32_t generation, uint8_t channel)
{
    uint8_t *slot = &contents[offset];
    static const uint8_t header[] = {'U', 'M', 'P', 'S', 1, 0, 0x6a, 1};
    static const uint8_t default_preset[PRESET_SIZE] = {
        [25] = 11U, [27] = 127U, [32] = 0x30U, [33] = 0x78U, [34] = 0x3eU,
    };
    memcpy(slot, header, sizeof(header));
    write_u32_le(&slot[8], generation);
    slot[HEADER_SIZE] = channel;
    slot[HEADER_SIZE + 1] = 0U;
    for (size_t i = 0; i < PRESET_COUNT; ++i) {
        memcpy(&slot[HEADER_SIZE + 2 + i * PRESET_SIZE], default_preset, sizeof(default_preset));
    }
    refresh_crc(slot);
    memcpy(&slot[MARKER_OFFSET], "DONE", 4U);
}

static void assert_loaded_channel(uint8_t expected)
{
    pedal_settings_t loaded;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_load(&storage, &loaded));
    TEST_ASSERT_EQUAL_UINT8(expected, loaded.device.midi_channel);
}

static void test_empty_or_undersized_storage(void)
{
    pedal_settings_t loaded = *pedal_settings_defaults();
    loaded.device.midi_channel = 13U;
    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, settings_storage_load(&storage, &loaded));
    TEST_ASSERT_EQUAL_UINT8(13U, loaded.device.midi_channel);

    flash.capacity = SLOT_SIZE;
    TEST_ASSERT_TRUE(settings_storage_init(&storage, &flash) != ERROR_CODE_OK);
    TEST_ASSERT_EQUAL_UINT(0U, erase_count);
}

static void test_initial_save_and_reinitialization(void)
{
    pedal_settings_t config = *pedal_settings_defaults();
    config.device.midi_channel = 8U;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_save(&storage, &config));
    TEST_ASSERT_EQUAL_UINT(1U, erase_count);
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_init(&storage, &flash));
    assert_loaded_channel(8U);
}

static void test_save_emits_stable_wire_format_and_restores_full_values(void)
{
    seed_default_record(0U, 0U, 1U);
    pedal_settings_t config = *pedal_settings_defaults();
    config.device = (device_settings_t){.midi_channel = 12U, .output = MIDI_OUTPUT_BOTH};
    const preset_t custom_preset = {
        .initial_program = 19U,
        .switches = {{.action = FOOTSWITCH_CC_MOMENTARY, .number = 64U, .on_value = 127U, .off_value = 1U}},
        .expression_cc = 22U,
        .expression_min = 2U,
        .expression_max = 119U,
        .expression_adc_min_uv = UINT32_C(0x00010203),
        .expression_adc_max_uv = UINT32_C(0x00040506),
    };
    config.presets[0] = custom_preset;
    config.presets[PRESET_COUNT - 1] = custom_preset;

    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_save(&storage, &config));
    TEST_ASSERT_EQUAL_UINT(SLOT_SIZE, last_erase_offset);
    const uint8_t *slot = &contents[SLOT_SIZE];
    /* CRC generated with zlib over the documented little-endian record. */
    static const uint8_t header[] = {
        'U', 'M', 'P', 'S', 1, 0, 0x6a, 1, 1, 0, 0, 0, 0x10, 0xf9, 0x99, 0x15, 12, 2,
    };
    static const uint8_t preset_bytes[PRESET_SIZE] = {
        19, 4, 64, 127, 1, [25] = 22, 2, 119, 3, 2, 1, 0, 6, 5, 4, 0,
    };
    TEST_ASSERT_EQUAL_HEX8_ARRAY(header, slot, sizeof(header));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(preset_bytes, &slot[HEADER_SIZE + 2], PRESET_SIZE);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(preset_bytes, &slot[HEADER_SIZE + 2 + 9 * PRESET_SIZE], PRESET_SIZE);
    TEST_ASSERT_EQUAL_HEX8_ARRAY("DONE", &slot[MARKER_OFFSET], 4U);

    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_init(&storage, &flash));
    pedal_settings_t loaded;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_load(&storage, &loaded));
    TEST_ASSERT_EQUAL_UINT8(12U, loaded.device.midi_channel);
    TEST_ASSERT_EQUAL(MIDI_OUTPUT_BOTH, loaded.device.output);
    const preset_t *restored = &loaded.presets[PRESET_COUNT - 1];
    TEST_ASSERT_EQUAL_UINT8(19U, restored->initial_program);
    TEST_ASSERT_EQUAL(FOOTSWITCH_CC_MOMENTARY, restored->switches[0].action);
    TEST_ASSERT_EQUAL_UINT8(64U, restored->switches[0].number);
    TEST_ASSERT_EQUAL_UINT8(127U, restored->switches[0].on_value);
    TEST_ASSERT_EQUAL_UINT8(1U, restored->switches[0].off_value);
    TEST_ASSERT_EQUAL_UINT8(22U, restored->expression_cc);
    TEST_ASSERT_EQUAL_UINT8(2U, restored->expression_min);
    TEST_ASSERT_EQUAL_UINT8(119U, restored->expression_max);
    TEST_ASSERT_EQUAL_HEX32(UINT32_C(0x00010203), restored->expression_adc_min_uv);
    TEST_ASSERT_EQUAL_HEX32(UINT32_C(0x00040506), restored->expression_adc_max_uv);
}

static void test_invalid_data_and_scan_error_do_not_wear_flash(void)
{
    seed_default_record(0U, 10U, 4U);
    pedal_settings_t config = *pedal_settings_defaults();
    config.device.midi_channel = 17U;
    TEST_ASSERT_TRUE(settings_storage_save(&storage, &config) != ERROR_CODE_OK);
    TEST_ASSERT_EQUAL_UINT(0U, erase_count);

    unreadable_slot = 1;
    config.device.midi_channel = 7U;
    TEST_ASSERT_EQUAL(ERROR_CODE_STORAGE, settings_storage_save(&storage, &config));
    TEST_ASSERT_EQUAL_UINT(0U, erase_count);
    assert_loaded_channel(4U);

    unreadable_slot = 0;
    pedal_settings_t loaded = config;
    TEST_ASSERT_EQUAL(ERROR_CODE_STORAGE, settings_storage_load(&storage, &loaded));
    TEST_ASSERT_EQUAL_UINT8(7U, loaded.device.midi_channel);
}

static void test_broken_records_fall_back_to_an_older_valid_slot(void)
{
    seed_default_record(0U, 10U, 4U);
    seed_default_record(SLOT_SIZE, 11U, 5U);
    contents[SLOT_SIZE + 8] ^= 1U;
    assert_loaded_channel(4U);

    seed_default_record(SLOT_SIZE, 11U, 5U);
    contents[SLOT_SIZE + 4] = 2U;
    refresh_crc(&contents[SLOT_SIZE]);
    assert_loaded_channel(4U);

    seed_default_record(SLOT_SIZE, 11U, 17U);
    assert_loaded_channel(4U);
    contents[MARKER_OFFSET] = 0xffU;
    pedal_settings_t loaded = *pedal_settings_defaults();
    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, settings_storage_load(&storage, &loaded));
}

static void test_erase_failure_preserves_previous_record(void)
{
    seed_default_record(0U, 7U, 4U);
    fail_erase = true;
    TEST_ASSERT_EQUAL(ERROR_CODE_STORAGE, settings_storage_save(&storage, pedal_settings_defaults()));
    TEST_ASSERT_EQUAL_UINT(SLOT_SIZE, last_erase_offset);
    assert_loaded_channel(4U);
}

static void test_torn_data_and_marker_preserve_previous_record(void)
{
    seed_default_record(0U, 7U, 4U);
    failing_write_offset = SLOT_SIZE;
    bytes_written_before_failure = 64U;
    TEST_ASSERT_EQUAL(ERROR_CODE_STORAGE, settings_storage_save(&storage, pedal_settings_defaults()));
    TEST_ASSERT_EQUAL_HEX8(0xffU, contents[SLOT_SIZE + MARKER_OFFSET]);
    assert_loaded_channel(4U);

    failing_write_offset = SLOT_SIZE + MARKER_OFFSET;
    bytes_written_before_failure = 2U;
    TEST_ASSERT_EQUAL(ERROR_CODE_STORAGE, settings_storage_save(&storage, pedal_settings_defaults()));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_init(&storage, &flash));
    assert_loaded_channel(4U);
}

static void test_marker_driver_failure_is_success_if_record_is_verifiable(void)
{
    seed_default_record(0U, 7U, 4U);
    failing_write_offset = SLOT_SIZE + MARKER_OFFSET;
    bytes_written_before_failure = PAGE_SIZE;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_save(&storage, pedal_settings_defaults()));
    assert_loaded_channel(1U);
}

static void test_retry_rescans_after_marker_readback_failure(void)
{
    seed_default_record(0U, 7U, 4U);
    fail_read_after_marker = true;
    TEST_ASSERT_EQUAL(ERROR_CODE_STORAGE, settings_storage_save(&storage, pedal_settings_defaults()));
    TEST_ASSERT_EQUAL_UINT(SLOT_SIZE, last_erase_offset);

    unreadable_slot = -1;
    fail_read_after_marker = false;
    assert_loaded_channel(1U);

    pedal_settings_t config = *pedal_settings_defaults();
    config.device.midi_channel = 8U;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_save(&storage, &config));
    TEST_ASSERT_EQUAL_UINT(0U, last_erase_offset);
    assert_loaded_channel(8U);
}

static void test_generation_wrap_and_tie(void)
{
    seed_default_record(0U, UINT32_MAX, 4U);
    seed_default_record(SLOT_SIZE, UINT32_MAX - 1U, 5U);
    assert_loaded_channel(4U);

    TEST_ASSERT_EQUAL(ERROR_CODE_OK, settings_storage_save(&storage, pedal_settings_defaults()));
    TEST_ASSERT_EQUAL_UINT(SLOT_SIZE, last_erase_offset);
    assert_loaded_channel(1U);

    seed_default_record(0U, 0U, 4U);
    assert_loaded_channel(4U);
    seed_default_record(0U, UINT32_C(0x80000000), 5U);
    assert_loaded_channel(5U);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_empty_or_undersized_storage);
    RUN_TEST(test_initial_save_and_reinitialization);
    RUN_TEST(test_save_emits_stable_wire_format_and_restores_full_values);
    RUN_TEST(test_invalid_data_and_scan_error_do_not_wear_flash);
    RUN_TEST(test_broken_records_fall_back_to_an_older_valid_slot);
    RUN_TEST(test_erase_failure_preserves_previous_record);
    RUN_TEST(test_torn_data_and_marker_preserve_previous_record);
    RUN_TEST(test_marker_driver_failure_is_success_if_record_is_verifiable);
    RUN_TEST(test_retry_rescans_after_marker_readback_failure);
    RUN_TEST(test_generation_wrap_and_tie);
    return UNITY_END();
}
