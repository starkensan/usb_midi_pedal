#include <setjmp.h>
#include <stdio.h>

#include "app/app_controller/app_controller.h"
#include "app/runtime/runtime.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/delay.h"
#include "lib/rtos_wrapper/rtos_task.h"
#include "unity.h"

static jmp_buf task_idle;
static rtos_task_entry_t controller_entry;
static error_code_t activation_result;
static runtime_config_t requested_config;
static log_level_t boot_log_level;
static char boot_log[80];

void setUp(void)
{
    controller_entry = NULL;
    activation_result = ERROR_CODE_OK;
    requested_config = (runtime_config_t){0};
    boot_log[0] = '\0';
}

void tearDown(void)
{
}

error_code_t rtos_task_init(rtos_task_t *task)
{
    (void)task;
    return ERROR_CODE_OK;
}

error_code_t rtos_task_create(rtos_task_t *task,
                              rtos_task_entry_t entry,
                              const char *name,
                              rtos_stack_word_t *stack_buffer,
                              size_t stack_depth,
                              void *parameter,
                              rtos_task_priority_t priority)
{
    (void)task;
    (void)name;
    (void)stack_buffer;
    (void)stack_depth;
    (void)parameter;
    (void)priority;
    controller_entry = entry;
    return ERROR_CODE_OK;
}

error_code_t rtos_delay_ms(uint32_t delay_ms)
{
    (void)delay_ms;
    longjmp(task_idle, 1);
}

error_code_t runtime_start(void)
{
    return ERROR_CODE_OK;
}

error_code_t runtime_activate(const runtime_config_t *config)
{
    TEST_ASSERT_EQUAL_CHAR('\0', boot_log[0]);
    requested_config = *config;
    return activation_result;
}

error_code_t logging_write(log_level_t level, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    (void)vsnprintf(boot_log, sizeof(boot_log), format, arguments);
    va_end(arguments);
    boot_log_level = level;
    return ERROR_CODE_OK;
}

static void run_controller_boot(void)
{
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, app_controller_start());
    TEST_ASSERT_NOT_NULL(controller_entry);
    if (setjmp(task_idle) == 0) {
        controller_entry(NULL);
        TEST_FAIL_MESSAGE("Controller task returned");
    }
}

static void enters_home_after_runtime_activation(void)
{
    run_controller_boot();

    TEST_ASSERT_EQUAL_UINT8(1U, requested_config.preset_number);
    TEST_ASSERT_EQUAL_UINT8(1U, requested_config.device.midi_channel);
    TEST_ASSERT_EQUAL(MIDI_OUTPUT_USB, requested_config.device.output);
    TEST_ASSERT_EQUAL_UINT8(11U, requested_config.preset.expression_cc);
    TEST_ASSERT_EQUAL_UINT32(4094000U, requested_config.preset.expression_adc_max_uv);
    TEST_ASSERT_EQUAL(LOG_LEVEL_INFO, boot_log_level);
    TEST_ASSERT_EQUAL_STRING("App Controller entered HOME_ACTIVE", boot_log);
}

static void reports_failure_instead_of_entering_home(void)
{
    activation_result = ERROR_CODE_TIMEOUT;
    run_controller_boot();

    char expected_log[80];
    (void)snprintf(expected_log, sizeof(expected_log), "App Controller boot failed (%d)",
                   (int)ERROR_CODE_TIMEOUT);
    TEST_ASSERT_EQUAL(LOG_LEVEL_ERROR, boot_log_level);
    TEST_ASSERT_EQUAL_STRING(expected_log, boot_log);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(enters_home_after_runtime_activation);
    RUN_TEST(reports_failure_instead_of_entering_home);
    return UNITY_END();
}
