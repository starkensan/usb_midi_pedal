#include "app_controller.h"
#include "settings_manager.h"

#include <stddef.h>

#include "app/runtime/runtime.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/delay.h"
#include "lib/rtos_wrapper/rtos_task.h"
#include "lib/state_machine/state_machine.h"

enum {
    APP_CONTROLLER_STACK_WORDS = 256,
};

enum {
    APP_STATE_BOOT = 0,
    APP_STATE_HOME_ACTIVE,
    APP_STATE_HOME_PRESET_SELECT,
    APP_STATE_HOME_APPLYING_PRESET,
    APP_STATE_HOME_DISABLING_PERFORMANCE,
    APP_STATE_SETTINGS_MENU,
    APP_STATE_SETTINGS_EDIT,
    APP_STATE_SETTINGS_SAVE,
    APP_STATE_SETTINGS_DISCARD_CONFIRM,
    APP_STATE_SETTINGS_FACTORY_RESET_CONFIRM,
    APP_STATE_COUNT,
};

enum {
    APP_STATE_EVENT_BOOT_COMPLETED = 0,
    APP_STATE_EVENT_ENCODER_ROTATED,
    APP_STATE_EVENT_ENCODER_SHORT_PRESSED,
    APP_STATE_EVENT_ENCODER_LONG_PRESSED,
    APP_STATE_EVENT_PRESET_APPLIED,
    APP_STATE_EVENT_PERFORMANCE_DISABLED,
    APP_STATE_EVENT_SETTINGS_EDIT_REQUESTED,
    APP_STATE_EVENT_SETTINGS_EDIT_CONFIRMED,
    APP_STATE_EVENT_SETTINGS_EDIT_CANCELLED,
    APP_STATE_EVENT_SETTINGS_SAVE_REQUESTED,
    APP_STATE_EVENT_SETTINGS_SAVE_SUCCEEDED,
    APP_STATE_EVENT_SETTINGS_SAVE_FAILED,
    APP_STATE_EVENT_SETTINGS_DISCARD_REQUESTED,
    APP_STATE_EVENT_SETTINGS_DISCARD_CONFIRMED,
    APP_STATE_EVENT_FACTORY_RESET_REQUESTED,
    APP_STATE_EVENT_FACTORY_RESET_CONFIRMED,
    APP_STATE_EVENT_FACTORY_RESET_FAILED,
    APP_STATE_EVENT_COUNT,
};

static settings_manager_t settings_manager;

static rtos_task_t task;
static rtos_stack_word_t task_stack[APP_CONTROLLER_STACK_WORDS];

static bool activate_initial_preset(void *parameter)
{
    (void)parameter;

    settings_manager_init(&settings_manager, NULL, NULL, NULL);
    const pedal_settings_t *settings = settings_manager_get_committed(&settings_manager);
    const runtime_config_t config = {
        .preset_number = 1U,
        .device = settings->device,
        .preset = settings->presets[0],
    };
    const error_code_t result = runtime_activate(&config);
    if (result != ERROR_CODE_OK) {
        LOG_ERROR("App Controller boot failed (%d)", (int)result);
        return false;
    }

    return true;
}

static const state_machine_cell_t transitions[APP_STATE_EVENT_COUNT][APP_STATE_COUNT] = {
    [APP_STATE_EVENT_BOOT_COMPLETED] = {
        [APP_STATE_BOOT] = SM_CELL_B(APP_STATE_HOME_ACTIVE, activate_initial_preset, NULL),
    },
    [APP_STATE_EVENT_ENCODER_ROTATED] = {
        [APP_STATE_HOME_ACTIVE] = SM_CELL_T(APP_STATE_HOME_PRESET_SELECT),
        [APP_STATE_HOME_PRESET_SELECT] = SM_CELL_T(APP_STATE_HOME_PRESET_SELECT),
    },
    [APP_STATE_EVENT_ENCODER_SHORT_PRESSED] = {
        [APP_STATE_HOME_PRESET_SELECT] = SM_CELL_T(APP_STATE_HOME_APPLYING_PRESET),
    },
    [APP_STATE_EVENT_ENCODER_LONG_PRESSED] = {
        [APP_STATE_HOME_ACTIVE] = SM_CELL_T(APP_STATE_HOME_DISABLING_PERFORMANCE),
        [APP_STATE_HOME_PRESET_SELECT] = SM_CELL_T(APP_STATE_HOME_DISABLING_PERFORMANCE),
        [APP_STATE_SETTINGS_MENU] = SM_CELL_T(APP_STATE_SETTINGS_DISCARD_CONFIRM),
    },
    [APP_STATE_EVENT_PRESET_APPLIED] = {
        [APP_STATE_HOME_APPLYING_PRESET] = SM_CELL_T(APP_STATE_HOME_ACTIVE),
    },
    [APP_STATE_EVENT_PERFORMANCE_DISABLED] = {
        [APP_STATE_HOME_DISABLING_PERFORMANCE] = SM_CELL_T(APP_STATE_SETTINGS_MENU),
    },
    [APP_STATE_EVENT_SETTINGS_EDIT_REQUESTED] = {
        [APP_STATE_SETTINGS_MENU] = SM_CELL_T(APP_STATE_SETTINGS_EDIT),
    },
    [APP_STATE_EVENT_SETTINGS_EDIT_CONFIRMED] = {
        [APP_STATE_SETTINGS_EDIT] = SM_CELL_T(APP_STATE_SETTINGS_MENU),
    },
    [APP_STATE_EVENT_SETTINGS_EDIT_CANCELLED] = {
        [APP_STATE_SETTINGS_EDIT] = SM_CELL_T(APP_STATE_SETTINGS_MENU),
    },
    [APP_STATE_EVENT_SETTINGS_SAVE_REQUESTED] = {
        [APP_STATE_SETTINGS_MENU] = SM_CELL_T(APP_STATE_SETTINGS_SAVE),
    },
    [APP_STATE_EVENT_SETTINGS_SAVE_SUCCEEDED] = {
        [APP_STATE_SETTINGS_SAVE] = SM_CELL_T(APP_STATE_HOME_ACTIVE),
    },
    [APP_STATE_EVENT_SETTINGS_SAVE_FAILED] = {
        [APP_STATE_SETTINGS_SAVE] = SM_CELL_T(APP_STATE_SETTINGS_MENU),
    },
    [APP_STATE_EVENT_SETTINGS_DISCARD_REQUESTED] = {
        [APP_STATE_SETTINGS_MENU] = SM_CELL_T(APP_STATE_SETTINGS_DISCARD_CONFIRM),
    },
    [APP_STATE_EVENT_SETTINGS_DISCARD_CONFIRMED] = {
        [APP_STATE_SETTINGS_DISCARD_CONFIRM] = SM_CELL_T(APP_STATE_HOME_ACTIVE),
    },
    [APP_STATE_EVENT_FACTORY_RESET_REQUESTED] = {
        [APP_STATE_SETTINGS_MENU] = SM_CELL_T(APP_STATE_SETTINGS_FACTORY_RESET_CONFIRM),
    },
    [APP_STATE_EVENT_FACTORY_RESET_CONFIRMED] = {
        [APP_STATE_SETTINGS_FACTORY_RESET_CONFIRM] = SM_CELL_T(APP_STATE_HOME_ACTIVE),
    },
    [APP_STATE_EVENT_FACTORY_RESET_FAILED] = {
        [APP_STATE_SETTINGS_FACTORY_RESET_CONFIRM] = SM_CELL_T(APP_STATE_SETTINGS_MENU),
    },
};

static error_code_t complete_boot(state_machine_t *machine, state_machine_state_t *state)
{
    error_code_t result = state_machine_init(machine, transitions, APP_STATE_EVENT_COUNT,
                                             APP_STATE_COUNT, APP_STATE_BOOT);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    result = state_machine_dispatch(machine, APP_STATE_EVENT_BOOT_COMPLETED);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    return state_machine_current_state(machine, state);
}

static void app_controller_task(void *parameter)
{
    (void)parameter;

    state_machine_t machine;
    state_machine_state_t state;
    const error_code_t result = complete_boot(&machine, &state);
    if (result != ERROR_CODE_OK) {
        LOG_ERROR("App Controller boot failed (%d)", (int)result);
    } else if (state == APP_STATE_HOME_ACTIVE) {
        LOG_INFO("App Controller entered HOME_ACTIVE");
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
