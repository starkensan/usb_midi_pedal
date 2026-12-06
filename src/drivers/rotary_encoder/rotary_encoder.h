#ifndef ROTARY_ENCODER_H
#define ROTARY_ENCODER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/input/rotary_encoder_input.h"

typedef void (*rotary_encoder_rotary_callback_t)(int direction, int32_t count);
typedef void (*rotary_encoder_switch_callback_t)(void);

typedef struct {
    uint32_t rotary_debounce_us;
    uint32_t switch_debounce_ms;
} rotary_encoder_config_t;

typedef struct {
    rotary_encoder_input_t input;
    rotary_encoder_config_t config;
    rotary_encoder_rotary_callback_t rotary_callback;
    rotary_encoder_switch_callback_t switch_callback;
    int32_t count;
    int direction;
} rotary_encoder_t;

/*
 * Initialize the board inputs and reset the instance.
 * Pass NULL for the default 1000 us rotation and 100 ms switch debounce.
 * Call all operations for an instance from the same task context.
 */
void rotary_encoder_init(rotary_encoder_t *encoder,
                         const rotary_encoder_config_t *config);

/* Pass NULL to remove a callback. Callbacks run synchronously during polling. */
void rotary_encoder_attach_rotary_callback(rotary_encoder_t *encoder,
                                           rotary_encoder_rotary_callback_t callback);
void rotary_encoder_attach_switch_callback(rotary_encoder_t *encoder,
                                           rotary_encoder_switch_callback_t callback);

/* Poll each input periodically. The first sample establishes the starting state. */
void rotary_encoder_check_encoder(rotary_encoder_t *encoder);
void rotary_encoder_check_switch(rotary_encoder_t *encoder);
/* Return the debounced pressed state from the most recent switch poll. */
bool rotary_encoder_is_switch_pressed(const rotary_encoder_t *encoder);

/* The direction is 0 until the first step, then the most recent step (-1 or +1). */
int rotary_encoder_get_direction(const rotary_encoder_t *encoder);
int32_t rotary_encoder_get_count(const rotary_encoder_t *encoder);
void rotary_encoder_set_count(rotary_encoder_t *encoder, int32_t count);
void rotary_encoder_clear_count(rotary_encoder_t *encoder);

#endif /* ROTARY_ENCODER_H */
