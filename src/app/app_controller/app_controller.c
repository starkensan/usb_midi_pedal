#include "app_controller.h"
#include "settings_manager.h"
#include "settings_ui.h"

#include <stddef.h>

#include "app/runtime/runtime.h"
#include "app/tasks/ui_task.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/mailbox.h"
#include "lib/rtos_wrapper/rtos_task.h"
#include "lib/state_machine/state_machine.h"

enum {
    APP_CONTROLLER_STACK_WORDS = 512,
    APP_CONTROLLER_INBOX_CAPACITY = 8,
    INITIAL_PRESET = 1,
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

typedef struct {
    state_machine_t machine;
    uint8_t active_preset;
    uint8_t edited_preset;
    ui_parameter_ref_t edit_target;
    bool runtime_reapply_required;
} controller_state_t;

static void initialize_settings(settings_storage_t *storage)
{
    if (storage == NULL) {
        settings_manager_init(&settings_manager, NULL, NULL, NULL);
        return;
    }

    pedal_settings_t loaded;
    const error_code_t result = settings_storage_load(storage, &loaded);
    if (result != ERROR_CODE_OK && result != ERROR_CODE_NOT_READY) {
        LOG_WARN("Settings load failed (%d)", (int)result);
    }
    settings_manager_init(&settings_manager, result == ERROR_CODE_OK ? &loaded : NULL,
                          settings_storage_save, storage);
}

static error_code_t activate_preset(uint8_t preset_number)
{
    const pedal_settings_t *settings = settings_manager_get_committed(&settings_manager);
    const runtime_config_t config = {
        .preset_number = preset_number,
        .device = settings->device,
        .preset = settings->presets[preset_number - 1U],
    };
    return runtime_activate(&config);
}

static bool activate_initial_preset(void *parameter)
{
    (void)parameter;

    const error_code_t result = activate_preset(INITIAL_PRESET);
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
        [APP_STATE_HOME_ACTIVE] = SM_CELL_T(APP_STATE_HOME_APPLYING_PRESET),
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

static bool is_home(state_machine_state_t state)
{
    return state == APP_STATE_HOME_ACTIVE || state == APP_STATE_HOME_PRESET_SELECT;
}

static void publish_runtime_status(const runtime_status_t *status)
{
    const ui_status_t snapshot = {
        .available = true,
        .preset = status->preset_number,
        .preset_count = PRESET_COUNT,
        .program = status->program,
        .midi_error = status->midi_error,
    };
    (void)ui_task_publish_status(&snapshot);
}

static bool apply_preset(controller_state_t *controller, state_machine_state_t state,
                         uint8_t selection)
{
    if (!is_home(state) || selection == 0U || selection > PRESET_COUNT) {
        return false;
    }
    if (activate_preset(selection) != ERROR_CODE_OK) {
        controller->runtime_reapply_required = activate_preset(controller->active_preset) != ERROR_CODE_OK;
        if (controller->runtime_reapply_required) {
            (void)runtime_set_performance(false);
            const ui_status_t unavailable = {0};
            (void)ui_task_publish_status(&unavailable);
        }
        return false;
    }

    controller->active_preset = selection;
    controller->runtime_reapply_required = false;
    return state_machine_dispatch(&controller->machine, APP_STATE_EVENT_ENCODER_SHORT_PRESSED) == ERROR_CODE_OK
        && state_machine_dispatch(&controller->machine, APP_STATE_EVENT_PRESET_APPLIED) == ERROR_CODE_OK;
}

static bool enter_settings(controller_state_t *controller, state_machine_state_t state)
{
    if (!is_home(state) || runtime_set_performance(false) != ERROR_CODE_OK) {
        return false;
    }

    controller->edited_preset = controller->active_preset;
    return state_machine_dispatch(&controller->machine, APP_STATE_EVENT_ENCODER_LONG_PRESSED) == ERROR_CODE_OK
        && state_machine_dispatch(&controller->machine, APP_STATE_EVENT_PERFORMANCE_DISABLED) == ERROR_CODE_OK;
}

static bool begin_edit(controller_state_t *controller, state_machine_state_t state,
                       ui_parameter_ref_t target, ui_event_t *reply)
{
    settings_ui_range_t range;
    if (state != APP_STATE_SETTINGS_MENU ||
        !settings_ui_read(&settings_manager, controller->edited_preset, target, &range)) {
        return false;
    }

    controller->edit_target = target;
    reply->data.reply.value = range.value;
    reply->data.reply.minimum = range.minimum;
    reply->data.reply.maximum = range.maximum;
    return state_machine_dispatch(&controller->machine, APP_STATE_EVENT_SETTINGS_EDIT_REQUESTED) == ERROR_CODE_OK;
}

static bool finish_edit(controller_state_t *controller, state_machine_state_t state,
                        const ui_command_t *command)
{
    const ui_parameter_ref_t target = command->data.parameter.target;
    if (state != APP_STATE_SETTINGS_EDIT || target.parameter != controller->edit_target.parameter ||
        target.footswitch != controller->edit_target.footswitch) {
        return false;
    }

    const bool commit = command->kind == UI_COMMAND_COMMIT_EDIT;
    if (commit && !settings_ui_write(&settings_manager, &controller->edited_preset,
                                     target, command->data.parameter.value)) {
        return false;
    }
    return state_machine_dispatch(&controller->machine, commit ? APP_STATE_EVENT_SETTINGS_EDIT_CONFIRMED
                                                               : APP_STATE_EVENT_SETTINGS_EDIT_CANCELLED)
        == ERROR_CODE_OK;
}

static bool activate_committed_settings(controller_state_t *controller)
{
    if (activate_preset(controller->active_preset) != ERROR_CODE_OK) {
        return false;
    }
    controller->runtime_reapply_required = false;
    return true;
}

static bool discard_settings(controller_state_t *controller, state_machine_state_t state)
{
    if (state != APP_STATE_SETTINGS_MENU) {
        return false;
    }
    const bool resumed = controller->runtime_reapply_required
        ? activate_committed_settings(controller)
        : runtime_set_performance(true) == ERROR_CODE_OK;
    if (!resumed) {
        return false;
    }

    settings_manager_discard(&settings_manager);
    return state_machine_dispatch(&controller->machine, APP_STATE_EVENT_SETTINGS_DISCARD_REQUESTED) == ERROR_CODE_OK
        && state_machine_dispatch(&controller->machine, APP_STATE_EVENT_SETTINGS_DISCARD_CONFIRMED) == ERROR_CODE_OK;
}

static bool persist_settings(controller_state_t *controller, state_machine_state_t state, bool factory_reset)
{
    if (state != APP_STATE_SETTINGS_MENU) {
        return false;
    }

    const state_machine_event_t requested = factory_reset ? APP_STATE_EVENT_FACTORY_RESET_REQUESTED
                                                          : APP_STATE_EVENT_SETTINGS_SAVE_REQUESTED;
    if (state_machine_dispatch(&controller->machine, requested) != ERROR_CODE_OK) {
        return false;
    }

    const error_code_t result = factory_reset ? settings_manager_factory_reset(&settings_manager)
                                              : settings_manager_save(&settings_manager);
    bool resumed = false;
    if (result == ERROR_CODE_OK) {
        /* The new settings are durable, even if Runtime cannot resume yet. */
        controller->runtime_reapply_required = true;
        resumed = activate_committed_settings(controller);
    }

    const state_machine_event_t completed = factory_reset
        ? (resumed ? APP_STATE_EVENT_FACTORY_RESET_CONFIRMED : APP_STATE_EVENT_FACTORY_RESET_FAILED)
        : (resumed ? APP_STATE_EVENT_SETTINGS_SAVE_SUCCEEDED : APP_STATE_EVENT_SETTINGS_SAVE_FAILED);
    return state_machine_dispatch(&controller->machine, completed) == ERROR_CODE_OK && resumed;
}

static bool execute_ui_command(controller_state_t *controller, const ui_command_t *command, ui_event_t *reply)
{
    state_machine_state_t state;
    if (state_machine_current_state(&controller->machine, &state) != ERROR_CODE_OK) {
        return false;
    }

    switch (command->kind) {
    case UI_COMMAND_ENTER_SETTINGS:
        return enter_settings(controller, state);
    case UI_COMMAND_APPLY_PRESET:
        return apply_preset(controller, state, command->data.preset);
    case UI_COMMAND_BEGIN_EDIT:
        return begin_edit(controller, state, command->data.parameter.target, reply);
    case UI_COMMAND_COMMIT_EDIT:
    case UI_COMMAND_CANCEL_EDIT:
        return finish_edit(controller, state, command);
    case UI_COMMAND_DISCARD_SETTINGS:
        return discard_settings(controller, state);
    case UI_COMMAND_SAVE_SETTINGS:
    case UI_COMMAND_FACTORY_RESET:
        return persist_settings(controller, state, command->kind == UI_COMMAND_FACTORY_RESET);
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
    initialize_settings(parameter);
    controller_state_t controller = {.active_preset = INITIAL_PRESET};
    state_machine_state_t state;
    const error_code_t result = complete_boot(&controller.machine, &state);
    if (result != ERROR_CODE_OK) {
        LOG_ERROR("App Controller boot failed (%d)", (int)result);
    } else if (state == APP_STATE_HOME_ACTIVE) {
        LOG_INFO("App Controller entered HOME_ACTIVE");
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
            ui_event_t reply = {
                .kind = UI_EVENT_REPLY,
                .data.reply.request_id = command->request_id,
            };
            reply.data.reply.success = execute_ui_command(&controller, command, &reply);
            deliver_ui_event(&reply);
        }
    }
}

error_code_t app_controller_start(settings_storage_t *storage)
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

    result = runtime_start(publish_runtime_status);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    return rtos_task_create(&task, app_controller_task, "app_controller", task_stack,
                            APP_CONTROLLER_STACK_WORDS, storage, RTOS_TASK_PRIORITY_LOW);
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
