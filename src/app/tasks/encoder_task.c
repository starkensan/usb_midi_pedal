#include "encoder_task.h"

#include "drivers/rotary_encoder/rotary_encoder.h"
#include "lib/rtos_wrapper/delay.h"
#include "lib/rtos_wrapper/rtos_task.h"

enum {
    ENCODER_TASK_STACK_WORDS = 256,
    ENCODER_POLL_INTERVAL_MS = 1,
    ENCODER_LONG_PRESS_MS = 2000,
    ENCODER_PENDING_BUTTONS = 2,
};

typedef struct {
    ui_event_kind_t kinds[ENCODER_PENDING_BUTTONS];
    size_t count;
} pending_buttons_t;

static struct {
    rtos_task_t task;
    rtos_stack_word_t stack[ENCODER_TASK_STACK_WORDS];
    encoder_event_sink_t sink;
    bool started;
} encoder_task_state;

static void send_pending_buttons(encoder_event_sink_t sink, pending_buttons_t *pending)
{
    while (pending->count != 0U) {
        const ui_event_t event = {.kind = pending->kinds[0]};
        if (sink(&event, 0U) != ERROR_CODE_OK) {
            return;
        }
        --pending->count;
        pending->kinds[0] = pending->kinds[1];
    }
}

static void run_encoder(void *parameter)
{
    const encoder_event_sink_t sink = *(const encoder_event_sink_t *)parameter;
    rotary_encoder_t encoder;
    rtos_periodic_delay_t period;
    pending_buttons_t pending = {0};
    bool was_pressed = false;
    bool long_press_queued = false;
    rtos_time_t pressed_at = 0U;

    rotary_encoder_init(&encoder, NULL);
    (void)rtos_periodic_delay_init(&period);

    for (;;) {
        rotary_encoder_check_encoder(&encoder);
        rotary_encoder_check_switch(&encoder);
        const bool pressed = rotary_encoder_is_switch_pressed(&encoder);

        /* Retry old button events before sending new input, without delaying the sampler. */
        send_pending_buttons(sink, &pending);
        if (pressed && !was_pressed) {
            pressed_at = rtos_time_now();
            long_press_queued = false;
        } else if (was_pressed && !long_press_queued && pending.count < ENCODER_PENDING_BUTTONS) {
            const bool long_press = rtos_time_elapsed_ms(pressed_at) >= ENCODER_LONG_PRESS_MS;
            if (long_press || !pressed) {
                pending.kinds[pending.count++] = long_press ? UI_EVENT_LONG_PRESS : UI_EVENT_SHORT_PRESS;
                long_press_queued = long_press;
                if (pending.count == 1U) {
                    send_pending_buttons(sink, &pending);
                }
            }
        }
        was_pressed = pressed;

        /* Clearing each consumed step keeps the driver's cumulative count from saturating. */
        const int32_t step = rotary_encoder_get_count(&encoder);
        if (step != 0) {
            rotary_encoder_clear_count(&encoder);
            if (pending.count == 0U) {
                const ui_event_t event = {.kind = UI_EVENT_ROTATE, .data.steps = (int16_t)step};
                (void)sink(&event, 0U);
            }
        }

        (void)rtos_periodic_delay_wait(&period, ENCODER_POLL_INTERVAL_MS);
    }
}

bool encoder_task_start(encoder_event_sink_t sink)
{
    if (encoder_task_state.started || sink == NULL || rtos_task_init(&encoder_task_state.task) != ERROR_CODE_OK) {
        return false;
    }

    encoder_task_state.sink = sink;
    encoder_task_state.started = rtos_task_create(&encoder_task_state.task, run_encoder, "encoder",
                                                  encoder_task_state.stack, ENCODER_TASK_STACK_WORDS,
                                                  &encoder_task_state.sink,
                                                  RTOS_TASK_PRIORITY_LOW) == ERROR_CODE_OK;
    return encoder_task_state.started;
}
