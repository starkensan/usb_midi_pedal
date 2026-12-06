#include "footswitch_debounce.h"

enum {
    REQUIRED_CONSECUTIVE_SAMPLES = 4,
};

bool footswitch_debounce_update(footswitch_debounce_t *state, bool valid, bool pressed)
{
    if (!valid) {
        state->consecutive = 0U;
        return false;
    }

    if (pressed != state->candidate_pressed) {
        state->candidate_pressed = pressed;
        state->consecutive = 0U;
    }

    if (state->consecutive < REQUIRED_CONSECUTIVE_SAMPLES) {
        ++state->consecutive;
    }
    if (state->consecutive != REQUIRED_CONSECUTIVE_SAMPLES) {
        return false;
    }

    if (!pressed) {
        state->armed = true;
        return false;
    }

    const bool emit_press = state->armed;
    state->armed = false;
    return emit_press;
}
