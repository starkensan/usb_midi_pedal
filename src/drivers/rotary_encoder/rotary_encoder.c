#include "rotary_encoder.h"

#include <stddef.h>

#include "board/board_config.h"
#include "hardware/gpio.h"
#include "pico/time.h"

enum {
    DEFAULT_ROTARY_DEBOUNCE_US = 1000,
    DEFAULT_SWITCH_DEBOUNCE_MS = 100,
    MICROSECONDS_PER_MILLISECOND = 1000,
};

static void init_input_pin(unsigned int pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
}

void rotary_encoder_init(rotary_encoder_t *encoder,
                         const rotary_encoder_config_t *config)
{
    const rotary_encoder_config_t defaults = {
        .rotary_debounce_us = DEFAULT_ROTARY_DEBOUNCE_US,
        .switch_debounce_ms = DEFAULT_SWITCH_DEBOUNCE_MS,
    };
    *encoder = (rotary_encoder_t){
        .config = config != NULL ? *config : defaults,
    };

    init_input_pin(BOARD_ENCODER_A_PIN);
    init_input_pin(BOARD_ENCODER_B_PIN);
    init_input_pin(BOARD_ENCODER_BUTTON_PIN);
}

void rotary_encoder_attach_rotary_callback(rotary_encoder_t *encoder,
                                           rotary_encoder_rotary_callback_t callback)
{
    encoder->rotary_callback = callback;
}

void rotary_encoder_attach_switch_callback(rotary_encoder_t *encoder,
                                           rotary_encoder_switch_callback_t callback)
{
    encoder->switch_callback = callback;
}

void rotary_encoder_check_encoder(rotary_encoder_t *encoder)
{
    const uint32_t levels = gpio_get_all();
    const bool phase_a_high = (levels & (UINT32_C(1) << BOARD_ENCODER_A_PIN)) != 0;
    const bool phase_b_high = (levels & (UINT32_C(1) << BOARD_ENCODER_B_PIN)) != 0;
    const int direction = rotary_encoder_input_check_rotation(&encoder->input,
                                                              phase_a_high,
                                                              phase_b_high,
                                                              time_us_64(),
                                                              encoder->config.rotary_debounce_us);
    if (direction == 0) {
        return;
    }

    encoder->direction = direction;
    if (direction > 0 && encoder->count < INT32_MAX) {
        ++encoder->count;
    } else if (direction < 0 && encoder->count > INT32_MIN) {
        --encoder->count;
    }

    if (encoder->rotary_callback != NULL) {
        encoder->rotary_callback(direction, encoder->count);
    }
}

void rotary_encoder_check_switch(rotary_encoder_t *encoder)
{
    const bool pressed = !gpio_get(BOARD_ENCODER_BUTTON_PIN);
    const uint64_t debounce_us = (uint64_t)encoder->config.switch_debounce_ms
                               * MICROSECONDS_PER_MILLISECOND;
    const bool released = rotary_encoder_input_check_switch(&encoder->input,
                                                            pressed,
                                                            time_us_64(),
                                                            debounce_us);
    if (released && encoder->switch_callback != NULL) {
        encoder->switch_callback();
    }
}

bool rotary_encoder_is_switch_pressed(const rotary_encoder_t *encoder)
{
    return encoder->input.switch_pressed;
}

int rotary_encoder_get_direction(const rotary_encoder_t *encoder)
{
    return encoder->direction;
}

int32_t rotary_encoder_get_count(const rotary_encoder_t *encoder)
{
    return encoder->count;
}

void rotary_encoder_set_count(rotary_encoder_t *encoder, int32_t count)
{
    encoder->count = count;
}

void rotary_encoder_clear_count(rotary_encoder_t *encoder)
{
    rotary_encoder_set_count(encoder, 0);
}
