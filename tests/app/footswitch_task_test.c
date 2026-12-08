#include <setjmp.h>

#include "app/runtime/runtime.h"
#include "app/tasks/footswitch_task.h"
#include "board/peripherals.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/delay.h"
#include "lib/rtos_wrapper/rtos_task.h"
#include "unity.h"

typedef struct {
    uint32_t mask;
    uint8_t scans;
    error_code_t result;
} scan_step_t;

static const scan_step_t steps[] = {
    {0x02U, 4U, ERROR_CODE_OK},  /* Switch 2 is held at startup. */
    {0x23U, 4U, ERROR_CODE_OK},  /* Switches 1 and 6 press together. */
    {0x23U, 4U, ERROR_CODE_OK},  /* Holding the switches must not repeat. */
    {0x21U, 4U, ERROR_CODE_OK},  /* Release and arm switch 2 independently. */
    {0x23U, 3U, ERROR_CODE_OK},
    {0U, 1U, ERROR_CODE_IO},     /* Break the consecutive samples for switch 2. */
    {0x23U, 3U, ERROR_CODE_OK},
    {0x23U, 1U, ERROR_CODE_OK},
};

typedef struct {
    size_t scan;
    uint8_t switch_index;
} press_t;

static const press_t expected_presses[] = {{8U, 0U}, {8U, 5U}, {24U, 1U}};
static size_t scan_number;
static size_t step_index;
static uint8_t scans_in_step;
static size_t press_index;
static jmp_buf end_of_script;
static rtos_task_entry_t entry;

void setUp(void) {}
void tearDown(void) {}

static error_code_t read_footswitches(uint32_t *mask)
{
    if (step_index >= sizeof(steps) / sizeof(steps[0])) {
        longjmp(end_of_script, 1);
    }
    ++scan_number;
    const scan_step_t *step = &steps[step_index];
    if (++scans_in_step == step->scans) {
        ++step_index;
        scans_in_step = 0U;
    }
    if (step->result == ERROR_CODE_OK) {
        *mask = step->mask;
    }
    return step->result;
}

static const footswitch_driver_t driver = {
    .switch_count = PRESET_FOOTSWITCH_COUNT,
    .read = read_footswitches,
};

const footswitch_driver_t *const board_footswitch = &driver;

error_code_t runtime_post_footswitch_press(uint8_t switch_index)
{
    TEST_ASSERT_LESS_THAN_size_t(sizeof(expected_presses) / sizeof(expected_presses[0]),
                                 press_index);
    const press_t *press = &expected_presses[press_index++];
    TEST_ASSERT_EQUAL_size_t(press->scan, scan_number);
    TEST_ASSERT_EQUAL_UINT8(press->switch_index, switch_index);
    return ERROR_CODE_OK;
}

error_code_t rtos_delay_ms(uint32_t delay_ms)
{
    TEST_ASSERT_EQUAL_UINT32(5U, delay_ms);
    return ERROR_CODE_OK;
}

error_code_t rtos_task_init(rtos_task_t *task)
{
    TEST_ASSERT_NOT_NULL(task);
    return ERROR_CODE_OK;
}

error_code_t rtos_task_create(rtos_task_t *task, rtos_task_entry_t task_entry, const char *name,
                             rtos_stack_word_t *stack, size_t depth, void *parameter,
                             rtos_task_priority_t priority)
{
    (void)task;
    (void)name;
    (void)stack;
    (void)depth;
    (void)parameter;
    (void)priority;
    entry = task_entry;
    return ERROR_CODE_OK;
}

error_code_t logging_write(log_level_t level, const char *format, ...)
{
    (void)level;
    (void)format;
    TEST_FAIL_MESSAGE("Unexpected dropped press");
    return ERROR_CODE_OK;
}

static void scans_debounce_independently_and_post_simultaneous_presses_in_order(void)
{
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, footswitch_task_start());
    TEST_ASSERT_TRUE(entry != NULL);
    if (setjmp(end_of_script) == 0) {
        entry(NULL);
        TEST_FAIL_MESSAGE("Footswitch task returned");
    }
    TEST_ASSERT_EQUAL_size_t(sizeof(expected_presses) / sizeof(expected_presses[0]), press_index);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(scans_debounce_independently_and_post_simultaneous_presses_in_order);
    return UNITY_END();
}
