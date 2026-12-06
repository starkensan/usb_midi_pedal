#include "pi_pedal_footswitch.h"

#include <stddef.h>

#include "board/pi_pedal_input_config.h"
#include "hardware/gpio.h"

static const uint footswitch_pins[] = PI_PEDAL_FOOTSWITCH_PINS;
enum { FOOTSWITCH_COUNT = sizeof(footswitch_pins) / sizeof(footswitch_pins[0]) };

static bool initialized;

static error_code_t footswitch_init(void)
{
    for (size_t index = 0; index < FOOTSWITCH_COUNT; ++index) {
        const uint pin = footswitch_pins[index];
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_IN);
        gpio_pull_up(pin);
    }

    initialized = true;
    return ERROR_CODE_OK;
}

static error_code_t footswitch_read(uint32_t *pressed_mask)
{
    if (pressed_mask == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (!initialized) {
        return ERROR_CODE_NOT_READY;
    }

    const uint32_t gpio_levels = gpio_get_all();
    uint32_t pressed = 0;
    for (size_t index = 0; index < FOOTSWITCH_COUNT; ++index) {
        if ((gpio_levels & (UINT32_C(1) << footswitch_pins[index])) == 0u) {
            pressed |= UINT32_C(1) << index;
        }
    }

    *pressed_mask = pressed;
    return ERROR_CODE_OK;
}

const footswitch_driver_t pi_pedal_footswitch_driver = {
    .init = footswitch_init,
    .switch_count = FOOTSWITCH_COUNT,
    .read = footswitch_read,
};
