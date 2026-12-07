#include "preset_record.h"

#include <stddef.h>
#include <string.h>

enum {
    VERSION_OFFSET = 4,
    LENGTH_OFFSET = 6,
    GENERATION_OFFSET = 8,
    CRC_OFFSET = 12,
    PAYLOAD_OFFSET = 16,
    PAYLOAD_SIZE = PRESET_RECORD_SIZE - PAYLOAD_OFFSET,
    FORMAT_VERSION = 1,
};

_Static_assert(2 + PRESET_COUNT * (12 + PRESET_FOOTSWITCH_COUNT * 4) == PAYLOAD_SIZE,
               "The settings shape must match version 1");
_Static_assert(MIDI_OUTPUT_USB == 0 && MIDI_OUTPUT_DIN == 1 && MIDI_OUTPUT_BOTH == 2,
               "MIDI output IDs must match version 1");
_Static_assert(FOOTSWITCH_PC_ABSOLUTE == 0 && FOOTSWITCH_PC_NEXT == 1 &&
               FOOTSWITCH_PC_PREVIOUS == 2 && FOOTSWITCH_CC_TOGGLE == 3 &&
               FOOTSWITCH_CC_MOMENTARY == 4, "Footswitch action IDs must match version 1");

static const uint8_t magic[] = {'U', 'M', 'P', 'S'};

static void write_u32(uint8_t *dst, uint32_t value)
{
    for (size_t i = 0; i < 4; ++i) {
        dst[i] = (uint8_t)(value >> (i * 8U));
    }
}

static uint32_t read_u32(const uint8_t *src)
{
    uint32_t value = 0U;
    for (size_t i = 0; i < 4; ++i) {
        value |= (uint32_t)src[i] << (i * 8U);
    }
    return value;
}

static uint32_t update_crc(uint32_t crc, const uint8_t *data, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8U; ++bit) {
            const uint32_t mask = 0U - (crc & 1U);
            crc = (crc >> 1U) ^ (UINT32_C(0xedb88320) & mask);
        }
    }
    return crc;
}

static uint32_t record_crc(const uint8_t record[PRESET_RECORD_SIZE])
{
    const uint32_t crc = update_crc(UINT32_MAX, record, CRC_OFFSET);
    return ~update_crc(crc, record + PAYLOAD_OFFSET, PAYLOAD_SIZE);
}

static void encode_payload(uint8_t *dst, const pedal_settings_t *settings)
{
    *dst++ = settings->device.midi_channel;
    *dst++ = (uint8_t)settings->device.output;
    for (size_t i = 0; i < PRESET_COUNT; ++i) {
        const preset_t *preset = &settings->presets[i];
        *dst++ = preset->initial_program;
        for (size_t j = 0; j < PRESET_FOOTSWITCH_COUNT; ++j) {
            const footswitch_assignment_t *assignment = &preset->switches[j];
            *dst++ = (uint8_t)assignment->action;
            *dst++ = assignment->number;
            *dst++ = assignment->on_value;
            *dst++ = assignment->off_value;
        }
        *dst++ = preset->expression_cc;
        *dst++ = preset->expression_min;
        *dst++ = preset->expression_max;
        write_u32(dst, preset->expression_adc_min_uv);
        dst += 4;
        write_u32(dst, preset->expression_adc_max_uv);
        dst += 4;
    }
}

static void decode_payload(const uint8_t *src, pedal_settings_t *settings)
{
    settings->device.midi_channel = *src++;
    settings->device.output = (midi_output_t)*src++;
    for (size_t i = 0; i < PRESET_COUNT; ++i) {
        preset_t *preset = &settings->presets[i];
        preset->initial_program = *src++;
        for (size_t j = 0; j < PRESET_FOOTSWITCH_COUNT; ++j) {
            footswitch_assignment_t *assignment = &preset->switches[j];
            assignment->action = (footswitch_action_t)*src++;
            assignment->number = *src++;
            assignment->on_value = *src++;
            assignment->off_value = *src++;
        }
        preset->expression_cc = *src++;
        preset->expression_min = *src++;
        preset->expression_max = *src++;
        preset->expression_adc_min_uv = read_u32(src);
        src += 4;
        preset->expression_adc_max_uv = read_u32(src);
        src += 4;
    }
}

bool preset_record_encode(uint8_t record[PRESET_RECORD_SIZE], const pedal_settings_t *settings,
                          uint32_t generation)
{
    if (record == NULL || !pedal_settings_is_valid(settings)) {
        return false;
    }

    memcpy(record, magic, sizeof(magic));
    record[VERSION_OFFSET] = FORMAT_VERSION;
    record[VERSION_OFFSET + 1] = 0U;
    record[LENGTH_OFFSET] = (uint8_t)PAYLOAD_SIZE;
    record[LENGTH_OFFSET + 1] = (uint8_t)(PAYLOAD_SIZE >> 8);
    write_u32(record + GENERATION_OFFSET, generation);
    encode_payload(record + PAYLOAD_OFFSET, settings);
    write_u32(record + CRC_OFFSET, record_crc(record));
    return true;
}

bool preset_record_decode(const uint8_t record[PRESET_RECORD_SIZE], pedal_settings_t *settings,
                          uint32_t *generation)
{
    if (record == NULL || settings == NULL || generation == NULL ||
        memcmp(record, magic, sizeof(magic)) != 0 ||
        record[VERSION_OFFSET] != FORMAT_VERSION || record[VERSION_OFFSET + 1] != 0U ||
        record[LENGTH_OFFSET] != (uint8_t)PAYLOAD_SIZE ||
        record[LENGTH_OFFSET + 1] != (uint8_t)(PAYLOAD_SIZE >> 8) ||
        read_u32(record + CRC_OFFSET) != record_crc(record)) {
        return false;
    }

    decode_payload(record + PAYLOAD_OFFSET, settings);
    if (!pedal_settings_is_valid(settings)) {
        return false;
    }

    *generation = read_u32(record + GENERATION_OFFSET);
    return true;
}
