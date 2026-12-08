#include <setjmp.h>

#include "unity.h"

/* Share the private message types with the mailbox fakes. */
#include "app/runtime/runtime.c"

enum { SCRIPT_CAPACITY = 8 };

typedef enum {
    SWITCH_PRESS,
    ALL_SWITCH_PRESSES,
    RECONFIGURE_WITH_QUEUED_PRESS,
    STOP_WITH_QUEUED_PRESS,
    MODE_REQUESTS_BEFORE_CONFIG,
} task_scenario_t;

typedef struct {
    error_code_t result;
    reply_type_t type;
    bool stale;
} scripted_reply_t;

static const runtime_config_t preset = {
    .preset_number = 1U,
    .device = {.midi_channel = 16U, .output = MIDI_OUTPUT_USB},
    .preset = {
        .initial_program = 5U,
        .switches = {
            {.action = FOOTSWITCH_PC_ABSOLUTE, .number = 47U},
            {.action = FOOTSWITCH_PC_ABSOLUTE, .number = 12U},
            {.action = FOOTSWITCH_PC_ABSOLUTE, .number = 19U},
            {.action = FOOTSWITCH_PC_ABSOLUTE, .number = 64U},
            {.action = FOOTSWITCH_PC_ABSOLUTE, .number = 3U},
            {.action = FOOTSWITCH_PC_ABSOLUTE, .number = 127U},
        },
    },
};

static jmp_buf task_idle;
static rtos_task_entry_t task_entry;
static void *task_parameter;
static runtime_config_t next_config;
static runtime_footswitch_event_t pending_event;
static bool event_queued;
static uint8_t switch_index;
static task_scenario_t task_scenario;
static unsigned iteration;
static unsigned send_count;
static unsigned warning_count;
static bool send_succeeds;
static uint8_t sent_channel;
static uint8_t sent_program;
static runtime_status_t statuses[SCRIPT_CAPACITY];
static size_t status_count;
static runtime_command_t sent_commands[SCRIPT_CAPACITY];
static size_t commands_sent;
static error_code_t command_send_result;
static const scripted_reply_t *reply_script;
static size_t reply_count;
static size_t replies_read;

void setUp(void)
{
    next_config = preset;
    event_queued = false;
    switch_index = 0U;
    task_scenario = SWITCH_PRESS;
    iteration = 0U;
    send_count = 0U;
    warning_count = 0U;
    send_succeeds = true;
    sent_channel = 0U;
    sent_program = 0U;
    status_count = 0U;
    commands_sent = 0U;
    command_send_result = ERROR_CODE_OK;
    reply_script = NULL;
    reply_count = 0U;
    replies_read = 0U;
    task_entry = NULL;
}

void tearDown(void) {}

static error_code_t next_task_command(runtime_command_t *command)
{
    *command = (runtime_command_t){.request_id = ++iteration};

    if (task_scenario == MODE_REQUESTS_BEFORE_CONFIG) {
        if (iteration > 2U) {
            longjmp(task_idle, 1);
        }
        TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
        command->type = iteration == 1U ? DISABLE_PERFORMANCE : ENABLE_PERFORMANCE;
        return ERROR_CODE_OK;
    }

    if (task_scenario == ALL_SWITCH_PRESSES && iteration >= 3U) {
        const unsigned index = iteration - 3U;
        if (index >= PRESET_FOOTSWITCH_COUNT) {
            longjmp(task_idle, 1);
        }
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_post_footswitch_press((uint8_t)index));
        return ERROR_CODE_TIMEOUT;
    }

    switch (iteration) {
    case 1:
        TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
        command->type = SET_CONFIG;
        command->config = next_config;
        return ERROR_CODE_OK;
    case 2:
        TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
        command->type = ENABLE_PERFORMANCE;
        return ERROR_CODE_OK;
    case 3:
        TEST_ASSERT_EQUAL_UINT(0U, send_count);
        TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE,
                          runtime_post_footswitch_press(PRESET_FOOTSWITCH_COUNT));
        TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, runtime_post_footswitch_press(UINT8_MAX));
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_post_footswitch_press(switch_index));
        if (task_scenario == RECONFIGURE_WITH_QUEUED_PRESS) {
            command->type = SET_CONFIG;
            command->config = preset;
            return ERROR_CODE_OK;
        }
        return ERROR_CODE_TIMEOUT;
    case 4:
        if (task_scenario == RECONFIGURE_WITH_QUEUED_PRESS) {
            TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
            command->type = ENABLE_PERFORMANCE;
            return ERROR_CODE_OK;
        }
        if (task_scenario == STOP_WITH_QUEUED_PRESS) {
            TEST_ASSERT_EQUAL_UINT(1U, send_count);
            TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_post_footswitch_press(0U));
            command->type = DISABLE_PERFORMANCE;
            return ERROR_CODE_OK;
        }
        return ERROR_CODE_TIMEOUT;
    case 5:
        if (task_scenario == STOP_WITH_QUEUED_PRESS) {
            TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
            command->type = ENABLE_PERFORMANCE;
            return ERROR_CODE_OK;
        }
        break;
    case 6:
        TEST_ASSERT_EQUAL_UINT(1U, send_count);
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_post_footswitch_press(0U));
        return ERROR_CODE_TIMEOUT;
    }
    longjmp(task_idle, 1);
}

static error_code_t scripted_controller_reply(runtime_reply_t *reply)
{
    TEST_ASSERT_NOT_EQUAL(0U, commands_sent);
    TEST_ASSERT_LESS_THAN_size_t(reply_count, replies_read);
    const scripted_reply_t scripted = reply_script[replies_read++];
    if (scripted.result == ERROR_CODE_OK) {
        const uint32_t request_id = sent_commands[commands_sent - 1U].request_id;
        *reply = (runtime_reply_t){
            .type = scripted.type,
            .request_id = request_id - (scripted.stale ? 1U : 0U),
        };
    }
    return scripted.result;
}

error_code_t mailbox_receive(mailbox_t *mailbox, void *message, uint32_t timeout_ms)
{
    if (mailbox == &command_queue) {
        TEST_ASSERT_EQUAL_UINT32(RUNTIME_COMMAND_WAIT_MS, timeout_ms);
        return next_task_command(message);
    }
    if (mailbox == &reply_queue) {
        TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, timeout_ms);
        return scripted_controller_reply(message);
    }

    TEST_ASSERT_EQUAL_PTR(&footswitch_queue, mailbox);
    TEST_ASSERT_EQUAL_UINT32(0U, timeout_ms);
    if (!event_queued || (task_scenario == RECONFIGURE_WITH_QUEUED_PRESS && iteration == 3U)
        || (task_scenario == STOP_WITH_QUEUED_PRESS && iteration == 4U)) {
        return ERROR_CODE_TIMEOUT;
    }

    *(runtime_footswitch_event_t *)message = pending_event;
    event_queued = false;
    return ERROR_CODE_OK;
}

static reply_type_t expected_task_reply(void)
{
    if (task_scenario == MODE_REQUESTS_BEFORE_CONFIG) {
        return RUNTIME_ERROR;
    }
    if (iteration == 1U || (task_scenario == RECONFIGURE_WITH_QUEUED_PRESS && iteration == 3U)) {
        return CONFIG_APPLIED;
    }
    return task_scenario == STOP_WITH_QUEUED_PRESS && iteration == 4U
               ? PERFORMANCE_DISABLED : PERFORMANCE_ENABLED;
}

error_code_t mailbox_send(mailbox_t *mailbox, const void *message, uint32_t timeout_ms)
{
    if (mailbox == &reply_queue) {
        const runtime_reply_t *reply = message;
        TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, timeout_ms);
        TEST_ASSERT_EQUAL_UINT32(iteration, reply->request_id);
        TEST_ASSERT_EQUAL(expected_task_reply(), reply->type);
        if (reply->type == PERFORMANCE_DISABLED) {
            TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
        }
        return ERROR_CODE_OK;
    }
    if (mailbox == &command_queue) {
        TEST_ASSERT_EQUAL_UINT32(RUNTIME_REQUEST_TIMEOUT_MS, timeout_ms);
        if (command_send_result == ERROR_CODE_OK) {
            TEST_ASSERT_LESS_THAN_size_t(SCRIPT_CAPACITY, commands_sent);
            sent_commands[commands_sent++] = *(const runtime_command_t *)message;
        }
        return command_send_result;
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
    TEST_ASSERT_NOT_NULL(storage);
    if (mailbox == &command_queue) {
        TEST_ASSERT_EQUAL_size_t(1U, capacity);
        TEST_ASSERT_EQUAL_size_t(sizeof(runtime_command_t), item_size);
    } else if (mailbox == &reply_queue) {
        TEST_ASSERT_EQUAL_size_t(1U, capacity);
        TEST_ASSERT_EQUAL_size_t(sizeof(runtime_reply_t), item_size);
    } else {
        TEST_ASSERT_EQUAL_PTR(&footswitch_queue, mailbox);
        TEST_ASSERT_EQUAL_size_t(FOOTSWITCH_EVENT_CAPACITY, capacity);
        TEST_ASSERT_EQUAL_size_t(sizeof(runtime_footswitch_event_t), item_size);
    }
    return ERROR_CODE_OK;
}

error_code_t rtos_task_init(rtos_task_t *handle)
{
    TEST_ASSERT_NOT_NULL(handle);
    return ERROR_CODE_OK;
}

error_code_t rtos_task_create(rtos_task_t *handle, rtos_task_entry_t entry, const char *name,
                             rtos_stack_word_t *stack, size_t depth, void *param,
                             rtos_task_priority_t priority)
{
    TEST_ASSERT_NOT_NULL(handle);
    TEST_ASSERT_NOT_NULL(stack);
    TEST_ASSERT_NOT_EQUAL(0U, depth);
    TEST_ASSERT_EQUAL_STRING("runtime", name);
    TEST_ASSERT_EQUAL(RTOS_TASK_PRIORITY_LOW, priority);
    task_entry = entry;
    task_parameter = param;
    return ERROR_CODE_OK;
}

bool usb_midi_send_program_change(uint8_t channel, uint8_t program)
{
    if (task_scenario == ALL_SWITCH_PRESSES) {
        TEST_ASSERT_LESS_THAN_UINT(PRESET_FOOTSWITCH_COUNT, send_count);
        TEST_ASSERT_EQUAL_UINT8(preset.preset.switches[send_count].number, program);
    }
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

static void capture_status(const runtime_status_t *status)
{
    TEST_ASSERT_LESS_THAN_size_t(SCRIPT_CAPACITY, status_count);
    statuses[status_count++] = *status;
}

static void run_task(void)
{
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_start(capture_status));
    TEST_ASSERT_TRUE(task_entry != NULL);
    if (setjmp(task_idle) == 0) {
        task_entry(task_parameter);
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
    TEST_ASSERT_EQUAL_size_t(2U, status_count);
    TEST_ASSERT_EQUAL_UINT8(preset.preset_number, statuses[0].preset_number);
    TEST_ASSERT_EQUAL_UINT8(preset.preset.initial_program, statuses[0].program);
    TEST_ASSERT_EQUAL_UINT8(sent_program, statuses[1].program);
    TEST_ASSERT_FALSE(statuses[1].midi_error);
}

static void din_only_assignment_does_not_send_usb(void)
{
    next_config.device.output = MIDI_OUTPUT_DIN;
    run_task();

    TEST_ASSERT_EQUAL_UINT(0U, send_count);
    TEST_ASSERT_EQUAL_size_t(1U, status_count);
}

static void switches_use_their_own_program_assignments(void)
{
    task_scenario = ALL_SWITCH_PRESSES;
    run_task();

    TEST_ASSERT_EQUAL_UINT(PRESET_FOOTSWITCH_COUNT, send_count);
    TEST_ASSERT_EQUAL_size_t(PRESET_FOOTSWITCH_COUNT + 1U, status_count);
    for (size_t index = 0U; index < PRESET_FOOTSWITCH_COUNT; ++index) {
        TEST_ASSERT_EQUAL_UINT8(preset.preset.switches[index].number, statuses[index + 1U].program);
    }
}

static void send_failure_does_not_replay_event_or_change_program(void)
{
    send_succeeds = false;
    run_task();

    TEST_ASSERT_EQUAL_UINT(1U, send_count);
    TEST_ASSERT_EQUAL_UINT(1U, warning_count);
    TEST_ASSERT_EQUAL_size_t(2U, status_count);
    TEST_ASSERT_EQUAL_UINT8(preset.preset.initial_program, statuses[1].program);
    TEST_ASSERT_TRUE(statuses[1].midi_error);
}

static void old_press_is_discarded_after_reconfiguration(void)
{
    task_scenario = RECONFIGURE_WITH_QUEUED_PRESS;
    switch_index = PRESET_FOOTSWITCH_COUNT - 1U;
    run_task();

    TEST_ASSERT_FALSE(event_queued);
    TEST_ASSERT_EQUAL_UINT(0U, send_count);
}

static void stopped_runtime_discards_old_presses_and_preserves_live_program_on_resume(void)
{
    task_scenario = STOP_WITH_QUEUED_PRESS;
    run_task();

    TEST_ASSERT_FALSE(event_queued);
    TEST_ASSERT_EQUAL_UINT(2U, send_count);
    TEST_ASSERT_EQUAL_size_t(3U, status_count);
    TEST_ASSERT_EQUAL_UINT8(preset.preset.switches[0].number, statuses[2].program);
    TEST_ASSERT_FALSE(statuses[2].midi_error);
}

static void unconfigured_runtime_rejects_mode_changes(void)
{
    task_scenario = MODE_REQUESTS_BEFORE_CONFIG;
    run_task();

    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_post_footswitch_press(0U));
    TEST_ASSERT_EQUAL_UINT(0U, send_count);
    TEST_ASSERT_EQUAL_size_t(0U, status_count);
}

static void waits_for_matching_config_and_mode_replies(void)
{
    const scripted_reply_t script[] = {
        {.result = ERROR_CODE_OK, .type = CONFIG_APPLIED, .stale = true},
        {.result = ERROR_CODE_TIMEOUT},
        {.result = ERROR_CODE_OK, .type = CONFIG_APPLIED},
        {.result = ERROR_CODE_OK, .type = PERFORMANCE_ENABLED},
        {.result = ERROR_CODE_OK, .type = PERFORMANCE_DISABLED, .stale = true},
        {.result = ERROR_CODE_TIMEOUT},
        {.result = ERROR_CODE_OK, .type = PERFORMANCE_DISABLED},
        {.result = ERROR_CODE_OK, .type = PERFORMANCE_ENABLED},
    };
    reply_script = script;
    reply_count = sizeof(script) / sizeof(script[0]);
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_start(NULL));

    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_activate(&preset));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_set_performance(false));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_set_performance(true));

    TEST_ASSERT_EQUAL_size_t(reply_count, replies_read);
    TEST_ASSERT_EQUAL_size_t(4U, commands_sent);
    TEST_ASSERT_EQUAL(SET_CONFIG, sent_commands[0].type);
    TEST_ASSERT_EQUAL_UINT8(preset.preset_number, sent_commands[0].config.preset_number);
    TEST_ASSERT_EQUAL_UINT8(preset.device.midi_channel, sent_commands[0].config.device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(preset.preset.initial_program, sent_commands[0].config.preset.initial_program);
    TEST_ASSERT_EQUAL(ENABLE_PERFORMANCE, sent_commands[1].type);
    TEST_ASSERT_EQUAL(DISABLE_PERFORMANCE, sent_commands[2].type);
    TEST_ASSERT_EQUAL(ENABLE_PERFORMANCE, sent_commands[3].type);
    for (size_t index = 1U; index < commands_sent; ++index) {
        TEST_ASSERT_NOT_EQUAL(sent_commands[index - 1U].request_id, sent_commands[index].request_id);
    }
}

static void rejects_failed_commands_without_waiting_for_unqueued_requests(void)
{
    const scripted_reply_t script[] = {
        {.result = ERROR_CODE_OK, .type = RUNTIME_ERROR},
    };
    reply_script = script;
    reply_count = sizeof(script) / sizeof(script[0]);
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_start(NULL));

    TEST_ASSERT_EQUAL(ERROR_CODE_INVALID_ARGUMENT, runtime_activate(NULL));
    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_set_performance(false));
    command_send_result = ERROR_CODE_TIMEOUT;
    TEST_ASSERT_EQUAL(ERROR_CODE_TIMEOUT, runtime_activate(&preset));

    TEST_ASSERT_EQUAL_size_t(reply_count, replies_read);
    TEST_ASSERT_EQUAL_size_t(1U, commands_sent);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(enabled_switch_uses_applied_program_and_channel);
    RUN_TEST(switches_use_their_own_program_assignments);
    RUN_TEST(din_only_assignment_does_not_send_usb);
    RUN_TEST(send_failure_does_not_replay_event_or_change_program);
    RUN_TEST(old_press_is_discarded_after_reconfiguration);
    RUN_TEST(stopped_runtime_discards_old_presses_and_preserves_live_program_on_resume);
    RUN_TEST(unconfigured_runtime_rejects_mode_changes);
    RUN_TEST(waits_for_matching_config_and_mode_replies);
    RUN_TEST(rejects_failed_commands_without_waiting_for_unqueued_requests);
    return UNITY_END();
}
