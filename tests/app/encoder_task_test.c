#include <setjmp.h>

#include "app/tasks/encoder_task.h"
#include "board/board_config.h"
#include "hardware/gpio.h"
#include "lib/rtos_wrapper/delay.h"
#include "lib/rtos_wrapper/rtos_task.h"
#include "pico/time.h"
#include "unity.h"

#define PIN_MASK(pin) (UINT32_C(1) << (pin))
#define PHASE_A PIN_MASK(BOARD_ENCODER_A_PIN)
#define PHASE_B PIN_MASK(BOARD_ENCODER_B_PIN)
#define BUTTON PIN_MASK(BOARD_ENCODER_BUTTON_PIN)
#define ENCODER_IDLE (PHASE_A | PHASE_B | BUTTON)
#define ARRAY_LENGTH(array) (sizeof(array) / sizeof((array)[0]))

typedef struct {
    uint32_t at_ms;
    uint32_t levels;
    bool queue_full;
} input_change_t;

typedef struct {
    uint32_t at_ms;
    ui_event_t event;
} received_event_t;

static const input_change_t *changes;
static size_t change_count;
static size_t next_change;
static uint32_t elapsed_ms;
static uint32_t stop_ms;
static rtos_time_t tick_base;
static uint32_t levels;
static bool queue_full;
static received_event_t received[8];
static size_t received_count;
static unsigned int rejected_rotations;
static unsigned int rejected_buttons;
static rtos_task_entry_t task_entry;
static void *task_parameter;
static jmp_buf stop_task;

void gpio_init(uint pin)
{
    (void)pin;
}

void gpio_set_dir(uint pin, bool out)
{
    (void)pin;
    TEST_ASSERT_FALSE(out);
}

void gpio_pull_up(uint pin)
{
    (void)pin;
}

bool gpio_get(uint pin)
{
    return (levels & PIN_MASK(pin)) != 0U;
}

uint32_t gpio_get_all(void)
{
    return levels;
}

uint64_t time_us_64(void)
{
    return (uint64_t)elapsed_ms * 1000U;
}

rtos_time_t rtos_time_now(void)
{
    return tick_base + elapsed_ms;
}

uint32_t rtos_time_elapsed_ms(rtos_time_t start)
{
    return rtos_time_now() - start;
}

error_code_t rtos_periodic_delay_init(rtos_periodic_delay_t *delay)
{
    TEST_ASSERT_NOT_NULL(delay);
    return ERROR_CODE_OK;
}

static void apply_input_changes(void)
{
    if (next_change < change_count && changes[next_change].at_ms == elapsed_ms) {
        levels = changes[next_change].levels;
        queue_full = changes[next_change].queue_full;
        ++next_change;
    }
}

error_code_t rtos_periodic_delay_wait(rtos_periodic_delay_t *delay, uint32_t period_ms)
{
    TEST_ASSERT_NOT_NULL(delay);
    TEST_ASSERT_EQUAL_UINT32(1U, period_ms);
    ++elapsed_ms;
    if (elapsed_ms == stop_ms) {
        longjmp(stop_task, 1);
    }
    apply_input_changes();
    return ERROR_CODE_OK;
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
    TEST_ASSERT_EQUAL_STRING("encoder", name);
    TEST_ASSERT_NOT_NULL(stack_buffer);
    TEST_ASSERT_NOT_EQUAL(0U, stack_depth);
    TEST_ASSERT_EQUAL(RTOS_TASK_PRIORITY_LOW, priority);
    task_entry = entry;
    task_parameter = parameter;
    return ERROR_CODE_OK;
}

static error_code_t capture_event(const ui_event_t *event, uint32_t timeout_ms)
{
    TEST_ASSERT_EQUAL_UINT32(0U, timeout_ms);
    if (queue_full) {
        if (event->kind == UI_EVENT_ROTATE) {
            ++rejected_rotations;
        } else {
            ++rejected_buttons;
        }
        return ERROR_CODE_TIMEOUT;
    }
    TEST_ASSERT_LESS_THAN_size_t(ARRAY_LENGTH(received), received_count);
    received[received_count++] = (received_event_t){.at_ms = elapsed_ms, .event = *event};
    return ERROR_CODE_OK;
}

static void ensure_task_created(void)
{
    if (task_entry == NULL) {
        TEST_ASSERT_TRUE(encoder_task_start(capture_event));
    }
}

static void run_input_script(const input_change_t *script, size_t count, uint32_t end_ms)
{
    ensure_task_created();
    changes = script;
    change_count = count;
    stop_ms = end_ms;
    apply_input_changes();
    if (setjmp(stop_task) == 0) {
        task_entry(task_parameter);
        TEST_FAIL_MESSAGE("Encoder task returned unexpectedly");
    }
    TEST_ASSERT_EQUAL_size_t(change_count, next_change);
}

void setUp(void)
{
    next_change = 0U;
    elapsed_ms = 0U;
    tick_base = 0U;
    levels = ENCODER_IDLE;
    queue_full = false;
    received_count = 0U;
    rejected_rotations = 0U;
    rejected_buttons = 0U;
}

void tearDown(void)
{
}

static void test_requires_a_sink_and_only_starts_once(void)
{
    TEST_ASSERT_FALSE(encoder_task_start(NULL));
    ensure_task_created();
    TEST_ASSERT_FALSE(encoder_task_start(capture_event));
}

static void test_polls_rotation_and_classifies_debounced_releases_at_the_threshold(void)
{
    static const input_change_t script[] = {
        {1U, PHASE_A | BUTTON, false},
        {2U, BUTTON, false},
        {3U, PHASE_B | BUTTON, false},
        {4U, BUTTON, false},
        {10U, PHASE_A | PHASE_B, false},
        {20U, ENCODER_IDLE, false},
        {30U, PHASE_A | PHASE_B, false},
        {629U, ENCODER_IDLE, false},
        {750U, PHASE_A | PHASE_B, false},
        {1350U, ENCODER_IDLE, false},
    };

    /* The first press crosses the FreeRTOS tick rollover. The GPIO clock keeps increasing. */
    tick_base = UINT32_MAX - 200U;
    run_input_script(script, ARRAY_LENGTH(script), 1600U);

    TEST_ASSERT_EQUAL_size_t(4U, received_count);
    TEST_ASSERT_EQUAL(UI_EVENT_ROTATE, received[0].event.kind);
    TEST_ASSERT_EQUAL_INT16(1, received[0].event.data.steps);
    TEST_ASSERT_EQUAL(UI_EVENT_ROTATE, received[1].event.kind);
    TEST_ASSERT_EQUAL_INT16(-1, received[1].event.data.steps);
    TEST_ASSERT_EQUAL(UI_EVENT_SHORT_PRESS, received[2].event.kind);
    TEST_ASSERT_EQUAL_UINT32(729U, received[2].at_ms);
    TEST_ASSERT_EQUAL(UI_EVENT_LONG_PRESS, received[3].event.kind);
    TEST_ASSERT_EQUAL_UINT32(1450U, received[3].at_ms);
}

static void test_retains_button_events_in_order_while_the_ui_queue_is_full(void)
{
    static const input_change_t script[] = {
        {1U, PHASE_A | BUTTON, true},
        {2U, BUTTON, true},
        {5U, PHASE_A | PHASE_B, true},
        {155U, ENCODER_IDLE, true},
        {280U, PHASE_A | PHASE_B, true},
        {300U, PHASE_A, true},
        {301U, 0U, true},
        {900U, ENCODER_IDLE, true},
        {1049U, PHASE_B | BUTTON, true},
        {1050U, BUTTON, false},
    };

    run_input_script(script, ARRAY_LENGTH(script), 1070U);

    TEST_ASSERT_EQUAL_UINT(1U, rejected_rotations);
    TEST_ASSERT_GREATER_THAN_UINT(0U, rejected_buttons);
    TEST_ASSERT_EQUAL_size_t(3U, received_count);
    TEST_ASSERT_EQUAL(UI_EVENT_SHORT_PRESS, received[0].event.kind);
    TEST_ASSERT_EQUAL_UINT32(1050U, received[0].at_ms);
    TEST_ASSERT_EQUAL(UI_EVENT_LONG_PRESS, received[1].event.kind);
    TEST_ASSERT_EQUAL_UINT32(1050U, received[1].at_ms);
    TEST_ASSERT_EQUAL(UI_EVENT_ROTATE, received[2].event.kind);
    TEST_ASSERT_EQUAL_INT16(-1, received[2].event.data.steps);
    TEST_ASSERT_EQUAL_UINT32(1050U, received[2].at_ms);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_requires_a_sink_and_only_starts_once);
    RUN_TEST(test_polls_rotation_and_classifies_debounced_releases_at_the_threshold);
    RUN_TEST(test_retains_button_events_in_order_while_the_ui_queue_is_full);
    return UNITY_END();
}
