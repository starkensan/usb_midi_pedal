#include <setjmp.h>
#include <string.h>

#include "app/tasks/ui_task.h"
#include "app/ui/ui_renderer.h"
#include "lib/graphics/framebuffer.h"
#include "lib/rtos_wrapper/delay.h"
#include "lib/rtos_wrapper/event_flags.h"
#include "lib/rtos_wrapper/mailbox.h"
#include "lib/rtos_wrapper/rtos_task.h"
#include "unity.h"

typedef struct {
    uint8_t *storage;
    size_t capacity;
    size_t item_size;
    size_t head;
    size_t count;
} test_mailbox_t;

typedef enum {
    COMMAND_SINK_READY,
    COMMAND_SINK_OFFLINE,
    COMMAND_SINK_FULL,
} command_sink_mode_t;

static test_mailbox_t mailboxes[2];
static size_t mailbox_count;
static rtos_task_entry_t task_entry;
static void *task_parameter;
static rtos_time_t clock_ms;
static event_flags_bits_t wake_bits;
static unsigned int wait_calls;
static unsigned int init_calls;
static unsigned int flush_calls;
static command_sink_mode_t command_sink_mode;
static ui_command_t received_command;
static jmp_buf stop_task;

static const ui_status_t latest_status = {
    .available = true, .preset = 2U, .preset_count = 2U, .program = 91U,
    .expression_available = true, .expression = 127U,
};

static error_code_t capture_command(const ui_command_t *command)
{
    TEST_ASSERT_EQUAL(UI_COMMAND_NONE, received_command.kind);
    TEST_ASSERT_EQUAL(UI_COMMAND_ENTER_SETTINGS, command->kind);
    TEST_ASSERT_NOT_EQUAL(0U, command->request_id);
    received_command = *command;
    return command_sink_mode == COMMAND_SINK_READY ? ERROR_CODE_OK : ERROR_CODE_TIMEOUT;
}

error_code_t mailbox_init(mailbox_t *mailbox, void *storage, size_t capacity, size_t item_size)
{
    TEST_ASSERT_LESS_THAN_size_t(2U, mailbox_count);
    test_mailbox_t *const queue = &mailboxes[mailbox_count++];
    *queue = (test_mailbox_t){.storage = storage, .capacity = capacity, .item_size = item_size};
    mailbox->handle = queue;
    return ERROR_CODE_OK;
}

error_code_t mailbox_send(mailbox_t *mailbox, const void *message, uint32_t timeout_ms)
{
    (void)timeout_ms;
    test_mailbox_t *const queue = mailbox->handle;
    if (queue->count == queue->capacity) {
        return ERROR_CODE_TIMEOUT;
    }
    const size_t tail = (queue->head + queue->count) % queue->capacity;
    memcpy(&queue->storage[tail * queue->item_size], message, queue->item_size);
    ++queue->count;
    return ERROR_CODE_OK;
}

error_code_t mailbox_receive(mailbox_t *mailbox, void *message, uint32_t timeout_ms)
{
    (void)timeout_ms;
    test_mailbox_t *const queue = mailbox->handle;
    if (queue->count == 0U) {
        return ERROR_CODE_TIMEOUT;
    }
    memcpy(message, &queue->storage[queue->head * queue->item_size], queue->item_size);
    queue->head = (queue->head + 1U) % queue->capacity;
    --queue->count;
    return ERROR_CODE_OK;
}

error_code_t mailbox_overwrite(mailbox_t *mailbox, const void *message)
{
    test_mailbox_t *const queue = mailbox->handle;
    TEST_ASSERT_EQUAL_size_t(1U, queue->capacity);
    memcpy(queue->storage, message, queue->item_size);
    queue->count = 1U;
    return ERROR_CODE_OK;
}

error_code_t event_flags_init(event_flags_t *flags)
{
    (void)flags;
    return ERROR_CODE_OK;
}

error_code_t event_flags_set(event_flags_t *flags, event_flags_bits_t bits)
{
    (void)flags;
    wake_bits |= bits;
    return ERROR_CODE_OK;
}

error_code_t event_flags_wait(event_flags_t *flags, event_flags_bits_t bits, bool wait_all,
                              bool clear_on_exit, uint32_t wait_ms, event_flags_bits_t *observed)
{
    (void)flags;
    TEST_ASSERT_FALSE(wait_all);
    TEST_ASSERT_TRUE(clear_on_exit);

    switch (++wait_calls) {
    case 1: {
        TEST_ASSERT_EQUAL_UINT(1U, init_calls);
        TEST_ASSERT_EQUAL_UINT(0U, flush_calls);
        TEST_ASSERT_EQUAL_UINT32(250U, wait_ms);
        const ui_status_t earlier_status = {.available = true, .preset = 1U, .preset_count = 2U};
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, ui_task_publish_status(&earlier_status));
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, ui_task_publish_status(&latest_status));
        clock_ms = 10U;
        break;
    }
    case 2:
        TEST_ASSERT_EQUAL_UINT(1U, init_calls);
        TEST_ASSERT_EQUAL_UINT32(240U, wait_ms);
        break;
    case 3:
        TEST_ASSERT_EQUAL_UINT(2U, init_calls);
        TEST_ASSERT_EQUAL_UINT(1U, flush_calls);
        TEST_ASSERT_EQUAL_UINT32(250U, wait_ms);
        break;
    case 4: {
        TEST_ASSERT_EQUAL_UINT(3U, init_calls);
        TEST_ASSERT_EQUAL_UINT(2U, flush_calls);
        TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, wait_ms);
        const ui_event_t event = {.kind = UI_EVENT_LONG_PRESS};
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, ui_task_post_event(&event, 0U));
        break;
    }
    case 5: {
        TEST_ASSERT_EQUAL_UINT(2U, flush_calls);
        TEST_ASSERT_EQUAL_UINT32(35U, wait_ms);
        if (command_sink_mode == COMMAND_SINK_OFFLINE) {
            TEST_ASSERT_EQUAL(UI_COMMAND_NONE, received_command.kind);
            break;
        }
        TEST_ASSERT_EQUAL(UI_COMMAND_ENTER_SETTINGS, received_command.kind);
        if (command_sink_mode == COMMAND_SINK_FULL) {
            break;
        }
        const ui_event_t reply = {
            .kind = UI_EVENT_REPLY,
            .data.reply = {.request_id = received_command.request_id, .success = true},
        };
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, ui_task_post_event(&reply, 0U));
        break;
    }
    case 6:
        if (command_sink_mode != COMMAND_SINK_READY) {
            TEST_ASSERT_EQUAL_UINT(3U, init_calls);
            TEST_ASSERT_EQUAL_UINT(3U, flush_calls);
            TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, wait_ms);
            longjmp(stop_task, 1);
        }
        TEST_ASSERT_EQUAL_UINT32(35U, wait_ms);
        break;
    case 7:
        TEST_ASSERT_EQUAL_UINT(3U, init_calls);
        TEST_ASSERT_EQUAL_UINT(3U, flush_calls);
        TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, wait_ms);
        longjmp(stop_task, 1);
        break;
    default:
        TEST_FAIL_MESSAGE("Unexpected UI task iteration");
    }

    *observed = wake_bits & bits;
    wake_bits &= ~bits;
    if (*observed != 0U) {
        return ERROR_CODE_OK;
    }
    TEST_ASSERT_NOT_EQUAL(UINT32_MAX, wait_ms);
    clock_ms += wait_ms;
    return ERROR_CODE_TIMEOUT;
}

rtos_time_t rtos_time_now(void)
{
    return clock_ms;
}

uint32_t rtos_time_elapsed_ms(rtos_time_t start)
{
    return clock_ms - start;
}

error_code_t rtos_task_init(rtos_task_t *task)
{
    (void)task;
    return ERROR_CODE_OK;
}

error_code_t rtos_task_create(rtos_task_t *task, rtos_task_entry_t entry, const char *name,
                              rtos_stack_word_t *stack_buffer, size_t stack_depth,
                              void *parameter, rtos_task_priority_t priority)
{
    (void)task;
    (void)name;
    TEST_ASSERT_NOT_NULL(stack_buffer);
    TEST_ASSERT_NOT_EQUAL(0U, stack_depth);
    TEST_ASSERT_LESS_THAN(RTOS_TASK_PRIORITY_LOW, priority);
    task_entry = entry;
    task_parameter = parameter;
    return ERROR_CODE_OK;
}

static bool display_init(void)
{
    if (++init_calls == 1U) {
        return false;
    }
    clock_ms += 100U;
    return true;
}

static void assert_frame(const uint8_t *data, size_t size, bool settings, bool rejected)
{
    ui_t expected_ui;
    framebuffer_t expected_frame;
    canvas_t canvas;
    ui_init(&expected_ui);
    ui_set_status(&expected_ui, &latest_status);
    if (settings) {
        TEST_ASSERT_TRUE(ui_stack_push(&expected_ui.navigation, &(ui_screen_t){
            .id = UI_SCREEN_MENU, .view.menu.id = UI_MENU_SETTINGS,
        }));
    }
    expected_ui.rejected = rejected;
    framebuffer_clear(&expected_frame);
    canvas_init(&canvas, &expected_frame);
    ui_render(&canvas, &expected_ui);
    TEST_ASSERT_EQUAL_MEMORY(framebuffer_data(&expected_frame), data, size);
}

static bool display_flush(const uint8_t *data, size_t size)
{
    TEST_ASSERT_EQUAL_size_t(FRAMEBUFFER_SIZE, size);
    ++flush_calls;
    if (flush_calls <= 2U) {
        assert_frame(data, size, false, false);
    } else {
        const bool settings = command_sink_mode == COMMAND_SINK_READY;
        assert_frame(data, size, settings, !settings);
    }
    return flush_calls != 1U;
}

void setUp(void) {}
void tearDown(void) {}

void test_ui_task_coalesces_status_and_retries_display_without_discarding_work(void)
{
    static const display_driver_t driver = {.init = display_init, .flush = display_flush};
    const ui_command_sink_t sink = command_sink_mode == COMMAND_SINK_OFFLINE ? NULL : capture_command;
    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, ui_task_publish_status(&latest_status));
    TEST_ASSERT_FALSE(ui_task_start(NULL, sink));
    TEST_ASSERT_TRUE(ui_task_start(&driver, sink));
    TEST_ASSERT_FALSE(ui_task_start(&driver, sink));
    TEST_ASSERT_TRUE(task_entry != NULL);

    if (setjmp(stop_task) == 0) {
        task_entry(task_parameter);
        TEST_FAIL_MESSAGE("UI task exited");
    }
}

int main(int argc, char **argv)
{
    if (argc >= 2 && strcmp(argv[1], "offline") == 0) {
        command_sink_mode = COMMAND_SINK_OFFLINE;
    } else if (argc >= 2 && strcmp(argv[1], "full") == 0) {
        command_sink_mode = COMMAND_SINK_FULL;
    }
    UNITY_BEGIN();
    RUN_TEST(test_ui_task_coalesces_status_and_retries_display_without_discarding_work);
    return UNITY_END();
}
