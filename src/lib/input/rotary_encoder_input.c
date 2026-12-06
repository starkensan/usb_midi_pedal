#include "rotary_encoder_input.h"

enum {
    PHASES_LOW = 0,
    PHASE_B_HIGH = 1,
    PHASE_A_HIGH = 2,
    PHASES_HIGH = PHASE_A_HIGH | PHASE_B_HIGH,
};

int rotary_encoder_input_check_rotation(rotary_encoder_input_t *input,
                                        bool phase_a_high,
                                        bool phase_b_high,
                                        uint64_t now_us,
                                        uint32_t debounce_us)
{
    const uint8_t phases = (phase_a_high ? PHASE_A_HIGH : 0)
                         | (phase_b_high ? PHASE_B_HIGH : 0);

    if (!input->phases_sampled) {
        input->phases_sampled = true;
        input->previous_phases = phases;
        input->rotary_change_time_us = now_us;
        return 0;
    }

    const uint8_t previous_phases = input->previous_phases;
    input->previous_phases = phases;
    if (phases == previous_phases
        || (phases ^ previous_phases) == PHASES_HIGH
        || now_us - input->rotary_change_time_us < debounce_us) {
        return 0;
    }

    input->rotary_change_time_us = now_us;
    if (phases != PHASES_LOW) {
        return 0;
    }

    return previous_phases == PHASE_A_HIGH ? 1 : -1;
}

bool rotary_encoder_input_check_switch(rotary_encoder_input_t *input,
                                       bool pressed,
                                       uint64_t now_us,
                                       uint64_t debounce_us)
{
    if (!input->switch_sampled || pressed != input->switch_candidate_pressed) {
        input->switch_sampled = true;
        input->switch_candidate_pressed = pressed;
        input->switch_change_time_us = now_us;
    }

    if (pressed == input->switch_pressed
        || now_us - input->switch_change_time_us < debounce_us) {
        return false;
    }

    input->switch_pressed = pressed;
    return !pressed;
}
