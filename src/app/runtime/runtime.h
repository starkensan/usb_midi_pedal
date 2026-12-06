#ifndef APP_RUNTIME_RUNTIME_H
#define APP_RUNTIME_RUNTIME_H

#include <stdint.h>

#include "error_code.h"

enum {
    RUNTIME_FOOTSWITCH_COUNT = 6,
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
    uint8_t preset_number;
    uint8_t midi_channel;
    midi_output_t output;
    uint8_t initial_program;
    footswitch_assignment_t switches[RUNTIME_FOOTSWITCH_COUNT];
    uint8_t expression_cc;
    uint8_t expression_min;
    uint8_t expression_max;
    uint16_t expression_adc_min;
    uint16_t expression_adc_max;
} runtime_config_t;

/* Create the Runtime task before starting the scheduler. */
error_code_t runtime_start(void);

/* Called by the App Controller task. Returns after both requests are acknowledged. */
error_code_t runtime_activate(const runtime_config_t *config);

/* Task context only. Enqueue switch 1 without blocking while performance is enabled. */
error_code_t runtime_post_footswitch_press(uint8_t switch_index);

#endif
