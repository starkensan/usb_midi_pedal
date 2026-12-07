#include "settings_ui.h"

#include <stddef.h>

enum { MIDI_VALUE_MAX = 127, MIDI_CHANNEL_MAX = 16 };

static const footswitch_action_t switch_modes[] = {
    [UI_SWITCH_PC] = FOOTSWITCH_PC_ABSOLUTE,
    [UI_SWITCH_PC_NEXT] = FOOTSWITCH_PC_NEXT,
    [UI_SWITCH_PC_PREVIOUS] = FOOTSWITCH_PC_PREVIOUS,
    [UI_SWITCH_CC_TOGGLE] = FOOTSWITCH_CC_TOGGLE,
    [UI_SWITCH_CC_MOMENTARY] = FOOTSWITCH_CC_MOMENTARY,
};

static const midi_output_t midi_outputs[] = {
    [UI_OUTPUT_USB] = MIDI_OUTPUT_USB,
    [UI_OUTPUT_DIN] = MIDI_OUTPUT_DIN,
    [UI_OUTPUT_BOTH] = MIDI_OUTPUT_BOTH,
};

static int32_t switch_mode_value(footswitch_action_t action)
{
    for (size_t index = 0U; index < sizeof(switch_modes) / sizeof(switch_modes[0]); ++index) {
        if (switch_modes[index] == action) {
            return (int32_t)index;
        }
    }
    return -1;
}

static int32_t midi_output_value(midi_output_t output)
{
    for (size_t index = 0U; index < sizeof(midi_outputs) / sizeof(midi_outputs[0]); ++index) {
        if (midi_outputs[index] == output) {
            return (int32_t)index;
        }
    }
    return -1;
}

static bool is_switch_parameter(ui_parameter_id_t parameter)
{
    switch (parameter) {
    case UI_PARAMETER_SWITCH_MODE:
    case UI_PARAMETER_SWITCH_PC:
    case UI_PARAMETER_SWITCH_CC:
    case UI_PARAMETER_SWITCH_ON_VALUE:
    case UI_PARAMETER_SWITCH_OFF_VALUE:
        return true;
    default:
        return false;
    }
}

static bool read_switch(const footswitch_assignment_t *assignment, ui_parameter_id_t parameter,
                        settings_ui_range_t *range)
{
    switch (parameter) {
    case UI_PARAMETER_SWITCH_MODE:
        *range = (settings_ui_range_t){switch_mode_value(assignment->action),
                                       UI_SWITCH_PC, UI_SWITCH_CC_MOMENTARY};
        return range->value >= range->minimum;
    case UI_PARAMETER_SWITCH_PC:
    case UI_PARAMETER_SWITCH_CC:
        *range = (settings_ui_range_t){assignment->number, 0, MIDI_VALUE_MAX};
        return true;
    case UI_PARAMETER_SWITCH_ON_VALUE:
        *range = (settings_ui_range_t){assignment->on_value, 0, MIDI_VALUE_MAX};
        return true;
    case UI_PARAMETER_SWITCH_OFF_VALUE:
        *range = (settings_ui_range_t){assignment->off_value, 0, MIDI_VALUE_MAX};
        return true;
    default:
        return false;
    }
}

bool settings_ui_read(const settings_manager_t *manager, uint8_t edited_preset,
                      ui_parameter_ref_t target, settings_ui_range_t *range)
{
    if (edited_preset == 0U || edited_preset > PRESET_COUNT || range == NULL) {
        return false;
    }

    const pedal_settings_t *draft = settings_manager_get_draft(manager);
    const preset_t *preset = &draft->presets[edited_preset - 1U];
    if (is_switch_parameter(target.parameter)) {
        if (target.footswitch == 0U || target.footswitch > PRESET_FOOTSWITCH_COUNT) {
            return false;
        }
        return read_switch(&preset->switches[target.footswitch - 1U], target.parameter, range);
    }
    if (target.footswitch != 0U) {
        return false;
    }

    switch (target.parameter) {
    case UI_PARAMETER_SETTINGS_PRESET:
        *range = (settings_ui_range_t){edited_preset, 1, PRESET_COUNT};
        return true;
    case UI_PARAMETER_MIDI_CHANNEL:
        *range = (settings_ui_range_t){draft->device.midi_channel, 1, MIDI_CHANNEL_MAX};
        return true;
    case UI_PARAMETER_MIDI_OUTPUT:
        *range = (settings_ui_range_t){midi_output_value(draft->device.output), UI_OUTPUT_USB, UI_OUTPUT_BOTH};
        return range->value >= range->minimum;
    case UI_PARAMETER_INITIAL_PC:
        *range = (settings_ui_range_t){preset->initial_program, 0, MIDI_VALUE_MAX};
        return true;
    case UI_PARAMETER_EXPRESSION_CC:
        *range = (settings_ui_range_t){preset->expression_cc, 0, MIDI_VALUE_MAX};
        return true;
    case UI_PARAMETER_EXPRESSION_MIN:
        *range = (settings_ui_range_t){preset->expression_min, 0, preset->expression_max};
        return true;
    case UI_PARAMETER_EXPRESSION_MAX:
        *range = (settings_ui_range_t){preset->expression_max, preset->expression_min, MIDI_VALUE_MAX};
        return true;
    default:
        return false;
    }
}

static void write_switch(footswitch_assignment_t *assignment, ui_parameter_id_t parameter, uint8_t value)
{
    switch (parameter) {
    case UI_PARAMETER_SWITCH_MODE:
        assignment->action = switch_modes[value];
        break;
    case UI_PARAMETER_SWITCH_PC:
    case UI_PARAMETER_SWITCH_CC:
        assignment->number = value;
        break;
    case UI_PARAMETER_SWITCH_ON_VALUE:
        assignment->on_value = value;
        break;
    case UI_PARAMETER_SWITCH_OFF_VALUE:
        assignment->off_value = value;
        break;
    default:
        break;
    }
}

static bool write_preset(settings_manager_t *manager, uint8_t edited_preset,
                         ui_parameter_ref_t target, uint8_t value)
{
    const pedal_settings_t *draft = settings_manager_get_draft(manager);
    preset_t preset = draft->presets[edited_preset - 1U];
    if (is_switch_parameter(target.parameter)) {
        write_switch(&preset.switches[target.footswitch - 1U], target.parameter, value);
        return settings_manager_set_preset(manager, edited_preset, &preset) == ERROR_CODE_OK;
    }

    switch (target.parameter) {
    case UI_PARAMETER_INITIAL_PC:
        preset.initial_program = value;
        break;
    case UI_PARAMETER_EXPRESSION_CC:
        preset.expression_cc = value;
        break;
    case UI_PARAMETER_EXPRESSION_MIN:
        preset.expression_min = value;
        break;
    case UI_PARAMETER_EXPRESSION_MAX:
        preset.expression_max = value;
        break;
    default:
        return false;
    }
    return settings_manager_set_preset(manager, edited_preset, &preset) == ERROR_CODE_OK;
}

bool settings_ui_write(settings_manager_t *manager, uint8_t *edited_preset,
                       ui_parameter_ref_t target, int32_t value)
{
    settings_ui_range_t range;
    if (!settings_ui_read(manager, *edited_preset, target, &range) ||
        value < range.minimum || value > range.maximum) {
        return false;
    }

    const uint8_t setting = (uint8_t)value;
    switch (target.parameter) {
    case UI_PARAMETER_SETTINGS_PRESET:
        *edited_preset = setting;
        return true;
    case UI_PARAMETER_MIDI_CHANNEL:
    case UI_PARAMETER_MIDI_OUTPUT: {
        const pedal_settings_t *draft = settings_manager_get_draft(manager);
        device_settings_t device = draft->device;
        if (target.parameter == UI_PARAMETER_MIDI_CHANNEL) {
            device.midi_channel = setting;
        } else {
            device.output = midi_outputs[setting];
        }
        return settings_manager_set_device(manager, &device) == ERROR_CODE_OK;
    }
    default:
        return write_preset(manager, *edited_preset, target, setting);
    }
}
