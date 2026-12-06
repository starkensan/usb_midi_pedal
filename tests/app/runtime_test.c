#include <setjmp.h>
#include "unity.h"

/* Drive the task's private mailbox protocol without a host scheduler. */
#include "app/runtime/runtime.c"

static const runtime_config_t preset = {
    .preset_number = 1U,
    .device = {.midi_channel = 16U, .output = MIDI_OUTPUT_USB},
    .preset = {
        .initial_program = 5U,
        .switches = {{.action = FOOTSWITCH_PC_ABSOLUTE, .number = 47U}},
    },
};

static jmp_buf task_idle;
static runtime_config_t next_config;
static runtime_footswitch_event_t pending_event;
static bool event_queued;
static unsigned iteration;
static unsigned send_count;
static unsigned warning_count;
static bool send_succeeds;
static bool reconfigure_after_press;
static uint8_t sent_channel;
static uint8_t sent_program;

void setUp(void)
{
    next_config = preset;
    event_queued = false;
    iteration = 0U;
    send_count = 0U;
    warning_count = 0U;
    send_succeeds = true;
    reconfigure_after_press = false;
    sent_channel = 0U;
    sent_program = 0U;
    atomic_store_explicit(&active_generation, 0U, memory_order_relaxed);
}

void tearDown(void) {}

error_code_t mailbox_receive(mailbox_t *mailbox, void *message, uint32_t timeout_ms)
{
    if (mailbox == &command_queue) {
        TEST_ASSERT_EQUAL_UINT32(RUNTIME_COMMAND_WAIT_MS, timeout_ms);
        runtime_command_t *command = message;
        switch (++iteration) {
        case 1:
            TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
            *command = (runtime_command_t){.type = SET_CONFIG, .config = next_config};
            return ERROR_CODE_OK;
        case 2:
            TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
            *command = (runtime_command_t){.type = ENABLE_PERFORMANCE};
            return ERROR_CODE_OK;
        case 3:
            TEST_ASSERT_EQUAL_UINT(0U, send_count);
            TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, runtime_post_footswitch_press(1U));
            TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_post_footswitch_press(0U));
            if (reconfigure_after_press) {
                *command = (runtime_command_t){.type = SET_CONFIG, .config = preset};
                return ERROR_CODE_OK;
            }
            return ERROR_CODE_TIMEOUT;
        case 4:
            if (reconfigure_after_press) {
                TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
                *command = (runtime_command_t){.type = ENABLE_PERFORMANCE};
                return ERROR_CODE_OK;
            }
            return ERROR_CODE_TIMEOUT;
        default:
            longjmp(task_idle, 1);
        }
    }

    TEST_ASSERT_EQUAL_PTR(&footswitch_queue, mailbox);
    TEST_ASSERT_EQUAL_UINT32(0U, timeout_ms);
    if (!event_queued || (reconfigure_after_press && iteration == 3U)) {
        return ERROR_CODE_TIMEOUT;
    }

    *(runtime_footswitch_event_t *)message = pending_event;
    event_queued = false;
    return ERROR_CODE_OK;
}

error_code_t mailbox_send(mailbox_t *mailbox, const void *message, uint32_t timeout_ms)
{
    if (mailbox == &reply_queue) {
        const runtime_reply_t *reply = message;
        TEST_ASSERT_EQUAL(iteration == 1U || iteration == 3U ? CONFIG_APPLIED : PERFORMANCE_ENABLED,
                          reply->type);
        return ERROR_CODE_OK;
    }

    TEST_ASSERT_EQUAL_PTR(&footswitch_queue, mailbox);
    TEST_ASSERT_EQUAL_UINT32(0U, timeout_ms);
    TEST_ASSERT_FALSE(event_queued);
    pending_event = *(const runtime_footswitch_event_t *)message;
    event_queued = true;
    return ERROR_CODE_OK;
}

error_code_t mailbox_init(mailbox_t *mailbox, void *storage, size_t capacity, size_t item_size)
{
    (void)mailbox;
    (void)storage;
    (void)capacity;
    (void)item_size;
    return ERROR_CODE_OK;
}

error_code_t rtos_task_init(rtos_task_t *handle)
{
    (void)handle;
    return ERROR_CODE_OK;
}

error_code_t rtos_task_create(rtos_task_t *handle, rtos_task_entry_t entry, const char *name,
                             rtos_stack_word_t *stack, size_t depth, void *param,
                             rtos_task_priority_t priority)
{
    (void)handle;
    (void)entry;
    (void)name;
    (void)stack;
    (void)depth;
    (void)param;
    (void)priority;
    return ERROR_CODE_OK;
}

bool usb_midi_send_program_change(uint8_t channel, uint8_t program)
{
    ++send_count;
    sent_channel = channel;
    sent_program = program;
    return send_succeeds;
}

error_code_t logging_write(log_level_t level, const char *format, ...)
{
    (void)format;
    TEST_ASSERT_EQUAL(LOG_LEVEL_WARN, level);
    ++warning_count;
    return ERROR_CODE_OK;
}

static void run_task(void)
{
    if (setjmp(task_idle) == 0) {
        runtime_task(NULL);
        TEST_FAIL_MESSAGE("Runtime task returned");
    }
}

static void enabled_switch_uses_applied_program_and_channel(void)
{
    run_task();

    TEST_ASSERT_EQUAL_UINT(1U, send_count);
    TEST_ASSERT_EQUAL_UINT(0U, warning_count);
    TEST_ASSERT_EQUAL_UINT8(15U, sent_channel);
    TEST_ASSERT_EQUAL_UINT8(47U, sent_program);
}

static void din_only_assignment_does_not_send_usb(void)
{
    next_config.device.output = MIDI_OUTPUT_DIN;
    run_task();
    TEST_ASSERT_EQUAL_UINT(0U, send_count);
}

static void send_failure_does_not_replay_event(void)
{
    send_succeeds = false;
    run_task();
    TEST_ASSERT_EQUAL_UINT(1U, send_count);
    TEST_ASSERT_EQUAL_UINT(1U, warning_count);
}

static void old_press_is_discarded_after_reconfiguration(void)
{
    reconfigure_after_press = true;
    run_task();
    TEST_ASSERT_FALSE(event_queued);
    TEST_ASSERT_EQUAL_UINT(0U, send_count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(enabled_switch_uses_applied_program_and_channel);
    RUN_TEST(din_only_assignment_does_not_send_usb);
    RUN_TEST(send_failure_does_not_replay_event);
    RUN_TEST(old_press_is_discarded_after_reconfiguration);
    return UNITY_END();
}
