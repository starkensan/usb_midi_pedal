#include "app_controller.h"

#include "app/runtime/runtime.h"
#include "app/tasks/ui_task.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/mailbox.h"
#include "lib/rtos_wrapper/rtos_task.h"
#include "lib/state_machine/state_machine.h"

enum {
    APP_CONTROLLER_STACK_WORDS = 256,
    APP_CONTROLLER_INBOX_CAPACITY = 8,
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

typedef enum {
    CONTROLLER_INPUT,
    CONTROLLER_UI_COMMAND,
} controller_message_kind_t;

typedef struct {
    controller_message_kind_t kind;
    union {
        ui_event_t input;
        ui_command_t command;
    } data;
} controller_message_t;

static mailbox_t inbox;
static controller_message_t inbox_storage[APP_CONTROLLER_INBOX_CAPACITY];

static bool activate_initial_preset(void *parameter)
{
    (void)parameter;

    const error_code_t result = runtime_activate(&initial_config);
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

static bool enter_settings(state_machine_t *machine, state_machine_state_t state)
{
    if (state != APP_STATE_HOME_ACTIVE && state != APP_STATE_HOME_PRESET_SELECT) {
        return false;
    }
    if (runtime_set_performance(false) != ERROR_CODE_OK) {
        return false;
    }

    return state_machine_dispatch(machine, APP_STATE_EVENT_ENCODER_LONG_PRESSED) == ERROR_CODE_OK
        && state_machine_dispatch(machine, APP_STATE_EVENT_PERFORMANCE_DISABLED) == ERROR_CODE_OK;
}

static bool discard_settings(state_machine_t *machine, state_machine_state_t state)
{
    if (state != APP_STATE_SETTINGS_MENU || runtime_set_performance(true) != ERROR_CODE_OK) {
        return false;
    }

    return state_machine_dispatch(machine, APP_STATE_EVENT_SETTINGS_DISCARD_REQUESTED) == ERROR_CODE_OK
        && state_machine_dispatch(machine, APP_STATE_EVENT_SETTINGS_DISCARD_CONFIRMED) == ERROR_CODE_OK;
}

static bool execute_ui_command(state_machine_t *machine, ui_command_kind_t kind)
{
    state_machine_state_t state;
    if (state_machine_current_state(machine, &state) != ERROR_CODE_OK) {
        return false;
    }

    switch (kind) {
    case UI_COMMAND_ENTER_SETTINGS:
        return enter_settings(machine, state);
    case UI_COMMAND_DISCARD_SETTINGS:
        return discard_settings(machine, state);
    default:
        return false;
    }
}

static void deliver_ui_event(const ui_event_t *event)
{
    /* The UI posts commands without waiting, so it can drain events while we wait. */
    const uint32_t timeout_ms = event->kind == UI_EVENT_ROTATE ? 0U : UINT32_MAX;
    (void)ui_task_post_event(event, timeout_ms);
}

static void app_controller_task(void *parameter)
{
    (void)parameter;

    state_machine_t machine = {0};
    state_machine_state_t state;
    const error_code_t result = complete_boot(&machine, &state);
    if (result != ERROR_CODE_OK) {
        LOG_ERROR("App Controller boot failed (%d)", (int)result);
    } else if (state == APP_STATE_HOME_ACTIVE) {
        LOG_INFO("App Controller entered HOME_ACTIVE");
        const ui_status_t status = {
            .available = true,
            .preset = initial_config.preset_number,
            .preset_count = 1U,
            .program = initial_config.initial_program,
            .expression_available = false,
        };
        (void)ui_task_publish_status(&status);
    }

    for (;;) {
        controller_message_t message;
        if (mailbox_receive(&inbox, &message, UINT32_MAX) != ERROR_CODE_OK) {
            continue;
        }

        if (message.kind == CONTROLLER_INPUT) {
            deliver_ui_event(&message.data.input);
        } else {
            const ui_command_t *command = &message.data.command;
            const ui_event_t reply = {
                .kind = UI_EVENT_REPLY,
                .data.reply = {
                    .request_id = command->request_id,
                    .success = execute_ui_command(&machine, command->kind),
                },
            };
            deliver_ui_event(&reply);
        }
    }
}

error_code_t app_controller_start(void)
{
    error_code_t result = mailbox_init(&inbox, inbox_storage, APP_CONTROLLER_INBOX_CAPACITY,
                                      sizeof(inbox_storage[0]));
    if (result != ERROR_CODE_OK) {
        return result;
    }

    result = rtos_task_init(&task);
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

error_code_t app_controller_post_encoder_event(const ui_event_t *event, uint32_t timeout_ms)
{
    if (event == NULL || (event->kind != UI_EVENT_ROTATE && event->kind != UI_EVENT_SHORT_PRESS
                          && event->kind != UI_EVENT_LONG_PRESS)) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    const controller_message_t message = {.kind = CONTROLLER_INPUT, .data.input = *event};
    return mailbox_send(&inbox, &message, timeout_ms);
}

error_code_t app_controller_post_ui_command(const ui_command_t *command)
{
    if (command == NULL || command->kind == UI_COMMAND_NONE || command->request_id == 0U) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    const controller_message_t message = {.kind = CONTROLLER_UI_COMMAND, .data.command = *command};
    return mailbox_send(&inbox, &message, 0U);
}
