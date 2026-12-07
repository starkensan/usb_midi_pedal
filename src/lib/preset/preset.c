#include "preset.h"

#include <stddef.h>

enum {
    MIDI_VALUE_MAX = 127,
    MIDI_CHANNEL_MAX = 16,
    DEFAULT_EXPRESSION_ADC_MAX_UV = 4094000,
};

#define DEFAULT_PRESET {                                    \
    .expression_cc = 11U,                                   \
    .expression_max = MIDI_VALUE_MAX,                       \
    .expression_adc_max_uv = DEFAULT_EXPRESSION_ADC_MAX_UV, \
}

static const pedal_settings_t defaults = {
    .device = {.midi_channel = 1U, .output = MIDI_OUTPUT_USB},
    .presets = {
        DEFAULT_PRESET, DEFAULT_PRESET, DEFAULT_PRESET, DEFAULT_PRESET, DEFAULT_PRESET,
        DEFAULT_PRESET, DEFAULT_PRESET, DEFAULT_PRESET, DEFAULT_PRESET, DEFAULT_PRESET,
    },
};

const pedal_settings_t *pedal_settings_defaults(void)
{
    return &defaults;
}

bool device_settings_is_valid(const device_settings_t *settings)
{
    return settings != NULL &&
           settings->midi_channel >= 1U && settings->midi_channel <= MIDI_CHANNEL_MAX &&
           (unsigned)settings->output <= MIDI_OUTPUT_BOTH;
}

bool preset_is_valid(const preset_t *preset)
{
    if (preset == NULL ||
        preset->initial_program > MIDI_VALUE_MAX ||
        preset->expression_cc > MIDI_VALUE_MAX ||
        preset->expression_min > preset->expression_max ||
        preset->expression_max > MIDI_VALUE_MAX ||
        preset->expression_adc_min_uv >= preset->expression_adc_max_uv) {
        return false;
    }

    for (size_t i = 0; i < PRESET_FOOTSWITCH_COUNT; ++i) {
        const footswitch_assignment_t *assignment = &preset->switches[i];
        if ((unsigned)assignment->action > FOOTSWITCH_CC_MOMENTARY ||
            assignment->number > MIDI_VALUE_MAX ||
            assignment->on_value > MIDI_VALUE_MAX ||
            assignment->off_value > MIDI_VALUE_MAX) {
            return false;
        }
    }

    return true;
}

bool pedal_settings_is_valid(const pedal_settings_t *settings)
{
    if (settings == NULL || !device_settings_is_valid(&settings->device)) {
        return false;
    }

    for (size_t i = 0; i < PRESET_COUNT; ++i) {
        if (!preset_is_valid(&settings->presets[i])) {
            return false;
        }
    }

    return true;
}
