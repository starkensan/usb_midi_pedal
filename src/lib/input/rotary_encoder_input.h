#ifndef ROTARY_ENCODER_INPUT_H
#define ROTARY_ENCODER_INPUT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t rotary_change_time_us;
    uint64_t switch_change_time_us;
    uint8_t previous_phases;
    bool phases_sampled;
    bool switch_candidate_pressed;
    bool switch_pressed;
    bool switch_sampled;
} rotary_encoder_input_t;

/* Return the direction of a valid step, or 0 when no step was detected. */
int rotary_encoder_input_check_rotation(rotary_encoder_input_t *input,
                                        bool phase_a_high,
                                        bool phase_b_high,
                                        uint64_t now_us,
                                        uint32_t debounce_us);

/* Return true once when a debounced press is followed by a debounced release. */
bool rotary_encoder_input_check_switch(rotary_encoder_input_t *input,
                                       bool pressed,
                                       uint64_t now_us,
                                       uint64_t debounce_us);

#endif /* ROTARY_ENCODER_INPUT_H */
