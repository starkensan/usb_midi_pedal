#include <setjmp.h>
#include <string.h>

#include "app/app_controller/app_state_machine.h"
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

static test_mailbox_t mailboxes[3];
static size_t mailbox_count;
static rtos_task_entry_t task_entry;
static void *task_parameter;
static rtos_time_t clock_ms;
static event_flags_bits_t wake_bits;
static unsigned int wait_calls;
static unsigned int init_calls;
static unsigned int flush_calls;
static bool controller_connected;
static app_state_t app_state;
static jmp_buf stop_task;

static const ui_status_t latest_status = {
    .available = true, .preset = 2U, .program = 91U, .expression = 127U,
};

static app_state_action_t transition_app(app_state_event_t event)
{
    app_state_transition_t transition;
    TEST_ASSERT_TRUE(app_state_machine_transition(app_state, event, &transition));
    app_state = transition.next_state;
    return transition.action;
}

error_code_t mailbox_init(mailbox_t *mailbox, void *storage, size_t capacity, size_t item_size)
{
    TEST_ASSERT_LESS_THAN_size_t(3U, mailbox_count);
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
        const ui_status_t earlier_status = {.available = true, .preset = 1U};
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
        ui_command_t command;
        if (!controller_connected) {
            TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, ui_task_receive_command(&command, 0U));
            break;
        }
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, ui_task_receive_command(&command, 0U));
        TEST_ASSERT_EQUAL(UI_COMMAND_ENTER_SETTINGS, command.kind);
        TEST_ASSERT_EQUAL(APP_STATE_ACTION_DISABLE_PERFORMANCE,
                          transition_app(APP_STATE_EVENT_ENCODER_LONG_PRESSED));
        TEST_ASSERT_EQUAL(APP_STATE_HOME_DISABLING_PERFORMANCE, app_state);
        (void)transition_app(APP_STATE_EVENT_PERFORMANCE_DISABLED);
        TEST_ASSERT_EQUAL(APP_STATE_SETTINGS_MENU, app_state);
        const ui_event_t reply = {
            .kind = UI_EVENT_REPLY,
            .data.reply = {.request_id = command.request_id, .success = true},
        };
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, ui_task_post_event(&reply, 0U));
        break;
    }
    case 6:
        if (!controller_connected) {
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

static void assert_home_frame(const uint8_t *data, size_t size, bool rejected)
{
    ui_t expected_ui;
    framebuffer_t expected_frame;
    canvas_t canvas;
    ui_init(&expected_ui);
    ui_set_status(&expected_ui, &latest_status);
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
        assert_home_frame(data, size, false);
    } else if (!controller_connected) {
        assert_home_frame(data, size, true);
    }
    return flush_calls != 1U;
}

void setUp(void) {}
void tearDown(void) {}

void test_ui_task_coalesces_status_and_retries_display_without_discarding_work(void)
{
    static const display_driver_t driver = {.init = display_init, .flush = display_flush};
    TEST_ASSERT_EQUAL(ERROR_CODE_NOT_READY, ui_task_publish_status(&latest_status));
    TEST_ASSERT_FALSE(ui_task_start(NULL, controller_connected));
    TEST_ASSERT_TRUE(ui_task_start(&driver, controller_connected));
    TEST_ASSERT_FALSE(ui_task_start(&driver, controller_connected));
    TEST_ASSERT_TRUE(task_entry != NULL);
    app_state = app_state_machine_initial_state();
    TEST_ASSERT_EQUAL(APP_STATE_ACTION_APPLY_PRESET, transition_app(APP_STATE_EVENT_BOOT_COMPLETED));

    if (setjmp(stop_task) == 0) {
        task_entry(task_parameter);
        TEST_FAIL_MESSAGE("UI task exited");
    }
}

int main(int argc, char **argv)
{
    controller_connected = argc < 2 || strcmp(argv[1], "offline") != 0;
    UNITY_BEGIN();
    RUN_TEST(test_ui_task_coalesces_status_and_retries_display_without_discarding_work);
    return UNITY_END();
}
