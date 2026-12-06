#include "app_controller.h"

#include "app_state_machine.h"
#include "app/runtime/runtime.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/delay.h"
#include "lib/rtos_wrapper/rtos_task.h"

enum {
    APP_CONTROLLER_STACK_WORDS = 256,
};

static const runtime_config_t initial_config = {
    .preset_number = 1U,
    .midi_channel = 1U,
    .output = MIDI_OUTPUT_USB,
    .initial_program = 0U,
    .switches = {{.action = FOOTSWITCH_PC_ABSOLUTE, .number = 0U}},
    .expression_cc = 11U,
    .expression_max = 127U,
    .expression_adc_max = 2047U,
};

static rtos_task_t task;
static rtos_stack_word_t task_stack[APP_CONTROLLER_STACK_WORDS];
static app_state_t state;

static error_code_t complete_boot(void)
{
    app_state_transition_t transition;
    if (!app_state_machine_transition(state, APP_STATE_EVENT_BOOT_COMPLETED, &transition)
        || transition.action != APP_STATE_ACTION_APPLY_PRESET) {
        return ERROR_CODE_NOT_READY;
    }

    const error_code_t result = runtime_activate(&initial_config);
    if (result == ERROR_CODE_OK) {
        state = transition.next_state;
    }

    return result;
}

static void app_controller_task(void *parameter)
{
    (void)parameter;
    state = app_state_machine_initial_state();

    const error_code_t result = complete_boot();
    if (result == ERROR_CODE_OK && state == APP_STATE_HOME_ACTIVE) {
        LOG_INFO("App Controller entered HOME_ACTIVE");
    } else {
        LOG_ERROR("App Controller boot failed (%d)", (int)result);
    }

    for (;;) {
        (void)rtos_delay_ms(UINT32_MAX);
    }
}

error_code_t app_controller_start(void)
{
    error_code_t result = rtos_task_init(&task);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    result = runtime_start();
    if (result != ERROR_CODE_OK) {
        return result;
    }

    return rtos_task_create(&task, app_controller_task, "app_controller", task_stack,
                            APP_CONTROLLER_STACK_WORDS, NULL, RTOS_TASK_PRIORITY_LOW);
}
