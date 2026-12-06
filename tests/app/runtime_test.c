#include <setjmp.h>

#include "unity.h"

/* Share the private message types with the mailbox fakes. */
#include "app/runtime/runtime.c"

enum { SCRIPT_CAPACITY = 8 };

typedef struct {
    error_code_t result;
    reply_type_t type;
    bool stale;
} scripted_reply_t;

static jmp_buf task_idle;
static rtos_task_entry_t task_entry;
static void *task_parameter;
static runtime_command_t sent_commands[SCRIPT_CAPACITY];
static size_t commands_sent;
static size_t commands_read;
static runtime_reply_t sent_replies[SCRIPT_CAPACITY];
static size_t replies_sent;
static const scripted_reply_t *reply_script;
static size_t reply_count;
static size_t scripted_replies_read;

void setUp(void)
{
    task_entry = NULL;
    commands_sent = 0;
    commands_read = 0;
    replies_sent = 0;
    scripted_replies_read = 0;
}

void tearDown(void)
{
}

error_code_t mailbox_init(mailbox_t *mailbox, void *storage, size_t capacity, size_t item_size)
{
    TEST_ASSERT_NOT_NULL(storage);
    TEST_ASSERT_EQUAL_size_t(1U, capacity);
    if (mailbox == &command_queue) {
        TEST_ASSERT_EQUAL_size_t(sizeof(runtime_command_t), item_size);
    } else {
        TEST_ASSERT_EQUAL_PTR(&reply_queue, mailbox);
        TEST_ASSERT_EQUAL_size_t(sizeof(runtime_reply_t), item_size);
    }
    return ERROR_CODE_OK;
}

error_code_t mailbox_send(mailbox_t *mailbox, const void *message, uint32_t timeout_ms)
{
    if (mailbox == &command_queue) {
        TEST_ASSERT_EQUAL_UINT32(1000U, timeout_ms);
        TEST_ASSERT_LESS_THAN_size_t(SCRIPT_CAPACITY, commands_sent);
        sent_commands[commands_sent++] = *(const runtime_command_t *)message;
    } else {
        TEST_ASSERT_EQUAL_PTR(&reply_queue, mailbox);
        TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, timeout_ms);
        TEST_ASSERT_LESS_THAN_size_t(SCRIPT_CAPACITY, replies_sent);
        sent_replies[replies_sent++] = *(const runtime_reply_t *)message;
    }
    return ERROR_CODE_OK;
}

error_code_t mailbox_receive(mailbox_t *mailbox, void *message, uint32_t timeout_ms)
{
    if (mailbox == &command_queue) {
        TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, timeout_ms);
        if (commands_read == commands_sent) {
            longjmp(task_idle, 1);
        }
        *(runtime_command_t *)message = sent_commands[commands_read++];
        return ERROR_CODE_OK;
    }

    TEST_ASSERT_EQUAL_PTR(&reply_queue, mailbox);
    TEST_ASSERT_NOT_EQUAL(0U, commands_sent);
    const runtime_command_t *const command = &sent_commands[commands_sent - 1U];
    TEST_ASSERT_EQUAL_UINT32(command->type == SET_CONFIG ? 1000U : UINT32_MAX, timeout_ms);
    TEST_ASSERT_LESS_THAN_size_t(reply_count, scripted_replies_read);
    const scripted_reply_t scripted = reply_script[scripted_replies_read++];
    if (scripted.result == ERROR_CODE_OK) {
        *(runtime_reply_t *)message = (runtime_reply_t){
            .type = scripted.type,
            .request_id = command->request_id - (scripted.stale ? 1U : 0U),
        };
    }
    return scripted.result;
}

error_code_t rtos_task_init(rtos_task_t *task)
{
    TEST_ASSERT_NOT_NULL(task);
    return ERROR_CODE_OK;
}

error_code_t rtos_task_create(rtos_task_t *task, rtos_task_entry_t entry, const char *name,
                              rtos_stack_word_t *stack_buffer, size_t stack_depth,
                              void *parameter, rtos_task_priority_t priority)
{
    TEST_ASSERT_NOT_NULL(task);
    TEST_ASSERT_NOT_NULL(stack_buffer);
    TEST_ASSERT_NOT_EQUAL(0U, stack_depth);
    TEST_ASSERT_EQUAL_STRING("runtime", name);
    TEST_ASSERT_EQUAL(RTOS_TASK_PRIORITY_LOW, priority);
    task_entry = entry;
    task_parameter = parameter;
    return ERROR_CODE_OK;
}

static void start_runtime(const scripted_reply_t *script, size_t count)
{
    reply_script = script;
    reply_count = count;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_start());
    TEST_ASSERT_TRUE(task_entry != NULL);
}

static void run_queued_commands(void)
{
    TEST_ASSERT_EQUAL_size_t(reply_count, scripted_replies_read);
    if (setjmp(task_idle) == 0) {
        task_entry(task_parameter);
        TEST_FAIL_MESSAGE("Runtime task returned");
    }
    TEST_ASSERT_EQUAL_size_t(commands_sent, replies_sent);
    for (size_t index = 0; index < replies_sent; ++index) {
        TEST_ASSERT_EQUAL_UINT32(sent_commands[index].request_id, sent_replies[index].request_id);
        if (index > 0U) {
            TEST_ASSERT_NOT_EQUAL(sent_commands[index - 1U].request_id, sent_commands[index].request_id);
        }
    }
}

static void activates_then_stops_and_resumes_without_reconfiguring(void)
{
    const scripted_reply_t script[] = {
        {.result = ERROR_CODE_OK, .type = CONFIG_APPLIED},
        {.result = ERROR_CODE_OK, .type = PERFORMANCE_ENABLED},
        {.result = ERROR_CODE_OK, .type = PERFORMANCE_DISABLED},
        {.result = ERROR_CODE_OK, .type = PERFORMANCE_ENABLED},
    };
    start_runtime(script, sizeof(script) / sizeof(script[0]));

    const runtime_config_t config = {.preset_number = 2U, .midi_channel = 4U, .initial_program = 91U};
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_activate(&config));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_set_performance(false));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, runtime_set_performance(true));

    TEST_ASSERT_EQUAL_size_t(4U, commands_sent);
    TEST_ASSERT_EQUAL(SET_CONFIG, sent_commands[0].type);
    TEST_ASSERT_EQUAL_UINT8(config.preset_number, sent_commands[0].config.preset_number);
    TEST_ASSERT_EQUAL_UINT8(config.midi_channel, sent_commands[0].config.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(config.initial_program, sent_commands[0].config.initial_program);
    TEST_ASSERT_EQUAL(ENABLE_PERFORMANCE, sent_commands[1].type);
    TEST_ASSERT_EQUAL(DISABLE_PERFORMANCE, sent_commands[2].type);
    TEST_ASSERT_EQUAL(ENABLE_PERFORMANCE, sent_commands[3].type);

    run_queued_commands();
    TEST_ASSERT_EQUAL(CONFIG_APPLIED, sent_replies[0].type);
    TEST_ASSERT_EQUAL(PERFORMANCE_ENABLED, sent_replies[1].type);
    TEST_ASSERT_EQUAL(PERFORMANCE_DISABLED, sent_replies[2].type);
    TEST_ASSERT_EQUAL(PERFORMANCE_ENABLED, sent_replies[3].type);
}

static void waits_for_the_matching_mode_reply_and_rejects_unconfigured_changes(void)
{
    const scripted_reply_t script[] = {
        {.result = ERROR_CODE_OK, .type = PERFORMANCE_DISABLED, .stale = true},
        {.result = ERROR_CODE_TIMEOUT},
        {.result = ERROR_CODE_OK, .type = RUNTIME_ERROR},
        {.result = ERROR_CODE_OK, .type = RUNTIME_ERROR},
    };
    start_runtime(script, sizeof(script) / sizeof(script[0]));

    TEST_ASSERT_EQUAL(ERROR_CODE_INVALID_ARGUMENT, runtime_activate(NULL));
    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_set_performance(false));
    TEST_ASSERT_EQUAL_size_t(3U, scripted_replies_read);
    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, runtime_set_performance(true));

    TEST_ASSERT_EQUAL_size_t(2U, commands_sent);
    run_queued_commands();
    TEST_ASSERT_EQUAL(RUNTIME_ERROR, sent_replies[0].type);
    TEST_ASSERT_EQUAL(RUNTIME_ERROR, sent_replies[1].type);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(activates_then_stops_and_resumes_without_reconfiguring);
    RUN_TEST(waits_for_the_matching_mode_reply_and_rejects_unconfigured_changes);
    return UNITY_END();
}
