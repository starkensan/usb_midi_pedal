#include "footswitch_task.h"

#include "app/runtime/runtime.h"
#include "board/peripherals.h"
#include "lib/input/footswitch_debounce.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/delay.h"
#include "lib/rtos_wrapper/rtos_task.h"

enum {
    FOOTSWITCH_STACK_WORDS = 256,
    FOOTSWITCH_POLL_MS = 5,
};

static rtos_task_t task;
static rtos_stack_word_t task_stack[FOOTSWITCH_STACK_WORDS];

static void footswitch_task(void *parameter)
{
    (void)parameter;
    footswitch_debounce_t debounce[PRESET_FOOTSWITCH_COUNT] = {0};
    const uint8_t switch_count = board_footswitch->switch_count < PRESET_FOOTSWITCH_COUNT
        ? board_footswitch->switch_count : PRESET_FOOTSWITCH_COUNT;

    for (;;) {
        uint32_t pressed_mask = 0U;
        const error_code_t read_result = board_footswitch->read(&pressed_mask);
        for (uint8_t switch_index = 0U; switch_index < switch_count; ++switch_index) {
            const bool pressed = (pressed_mask & (UINT32_C(1) << switch_index)) != 0U;
            if (footswitch_debounce_update(&debounce[switch_index],
                                           read_result == ERROR_CODE_OK, pressed)) {
                const error_code_t result = runtime_post_footswitch_press(switch_index);
                if (result != ERROR_CODE_OK && result != ERROR_CODE_NOT_READY) {
                    LOG_WARN("Footswitch press dropped (%d)", (int)result);
                }
            }
        }

        /* Delay from this sample, even if scheduling or I2C stretched the interval. */
        (void)rtos_delay_ms(FOOTSWITCH_POLL_MS);
    }
}

error_code_t footswitch_task_start(void)
{
    const error_code_t result = rtos_task_init(&task);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    return rtos_task_create(&task, footswitch_task, "footswitch", task_stack, FOOTSWITCH_STACK_WORDS,
                            NULL, RTOS_TASK_PRIORITY_LOW);
}
