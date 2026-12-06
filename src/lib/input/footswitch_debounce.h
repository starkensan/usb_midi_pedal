#ifndef LIB_INPUT_FOOTSWITCH_DEBOUNCE_H
#define LIB_INPUT_FOOTSWITCH_DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

/* Zero-initialize. The first press is accepted after a stable release. */
typedef struct {
    uint8_t consecutive;
    bool candidate_pressed;
    bool armed;
} footswitch_debounce_t;

/* An invalid sample interrupts qualification without changing the armed state.
 * Returns true once per qualified press. */
bool footswitch_debounce_update(footswitch_debounce_t *state, bool valid, bool pressed);

#endif
