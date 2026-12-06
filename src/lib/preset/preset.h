#ifndef LIB_PRESET_PRESET_H
#define LIB_PRESET_PRESET_H

#include <stdbool.h>
#include <stdint.h>

enum {
    PRESET_COUNT = 10,
    PRESET_FOOTSWITCH_COUNT = 6,
};

typedef enum {
    MIDI_OUTPUT_USB,
    MIDI_OUTPUT_DIN,
    MIDI_OUTPUT_BOTH,
} midi_output_t;

typedef enum {
    FOOTSWITCH_PC_ABSOLUTE,
    FOOTSWITCH_PC_NEXT,
    FOOTSWITCH_PC_PREVIOUS,
    FOOTSWITCH_CC_TOGGLE,
    FOOTSWITCH_CC_MOMENTARY,
} footswitch_action_t;

typedef struct {
    footswitch_action_t action;
    uint8_t number;
    uint8_t on_value;
    uint8_t off_value;
} footswitch_assignment_t;

typedef struct {
    uint8_t midi_channel;
    midi_output_t output;
} device_settings_t;

typedef struct {
    uint8_t initial_program;
    footswitch_assignment_t switches[PRESET_FOOTSWITCH_COUNT];
    uint8_t expression_cc;
    uint8_t expression_min;
    uint8_t expression_max;
    uint32_t expression_adc_min_uv;
    uint32_t expression_adc_max_uv;
} preset_t;

typedef struct {
    device_settings_t device;
    preset_t presets[PRESET_COUNT];
} pedal_settings_t;

const pedal_settings_t *pedal_settings_defaults(void);
bool device_settings_is_valid(const device_settings_t *settings);
bool preset_is_valid(const preset_t *preset);
bool pedal_settings_is_valid(const pedal_settings_t *settings);

#endif
