#include "runtime.h"

#include "lib/rtos_wrapper/mailbox.h"
#include "lib/rtos_wrapper/rtos_task.h"

enum {
    RUNTIME_STACK_WORDS = 256,
    RUNTIME_REQUEST_TIMEOUT_MS = 1000,
};

typedef enum {
    SET_CONFIG,
    ENABLE_PERFORMANCE,
    DISABLE_PERFORMANCE,
} command_type_t;

typedef enum {
    CONFIG_APPLIED,
    PERFORMANCE_ENABLED,
    PERFORMANCE_DISABLED,
    RUNTIME_ERROR,
} reply_type_t;

typedef enum {
    RUNTIME_UNCONFIGURED,
    RUNTIME_READY,
    RUNTIME_PERFORMANCE_ENABLED,
} runtime_mode_t;

typedef struct {
    command_type_t type;
    uint32_t request_id;
    runtime_config_t config;
} runtime_command_t;

typedef struct {
    reply_type_t type;
    uint32_t request_id;
} runtime_reply_t;

static mailbox_t command_queue;
static mailbox_t reply_queue;
static runtime_command_t command_storage;
static runtime_reply_t reply_storage;
static rtos_task_t task;
static rtos_stack_word_t task_stack[RUNTIME_STACK_WORDS];

static void runtime_task(void *parameter)
{
    (void)parameter;
    runtime_config_t config = {0};
    runtime_mode_t mode = RUNTIME_UNCONFIGURED;

    for (;;) {
        runtime_command_t command;
        if (mailbox_receive(&command_queue, &command, UINT32_MAX) != ERROR_CODE_OK) {
            continue;
        }

        runtime_reply_t reply = {
            .type = RUNTIME_ERROR,
            .request_id = command.request_id,
        };

        switch (command.type) {
        case SET_CONFIG:
            if (command.config.preset_number != 0U) {
                config = command.config;
                mode = RUNTIME_READY;
                reply.type = CONFIG_APPLIED;
            }
            break;
        case ENABLE_PERFORMANCE:
            if (mode != RUNTIME_UNCONFIGURED && config.preset_number != 0U) {
                mode = RUNTIME_PERFORMANCE_ENABLED;
                reply.type = PERFORMANCE_ENABLED;
            }
            break;
        case DISABLE_PERFORMANCE:
            if (mode != RUNTIME_UNCONFIGURED) {
                mode = RUNTIME_READY;
                reply.type = PERFORMANCE_DISABLED;
            }
            break;
        }

        (void)mailbox_send(&reply_queue, &reply, UINT32_MAX);
    }
}

static error_code_t request(command_type_t type,
                            const runtime_config_t *config,
                            reply_type_t expected_reply)
{
    static uint32_t request_id;
    runtime_command_t command = {
        .type = type,
        .request_id = ++request_id,
    };
    if (config != NULL) {
        command.config = *config;
    }

    error_code_t result = mailbox_send(&command_queue, &command, RUNTIME_REQUEST_TIMEOUT_MS);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    if (type == SET_CONFIG) {
        runtime_reply_t reply;
        result = mailbox_receive(&reply_queue, &reply, RUNTIME_REQUEST_TIMEOUT_MS);
        if (result != ERROR_CODE_OK) {
            return result;
        }
        return reply.request_id == command.request_id && reply.type == expected_reply
                   ? ERROR_CODE_OK : ERROR_CODE_NOT_READY;
    }

    /* A queued mode change can still take effect. Wait for its own reply before reporting success or failure. */
    for (;;) {
        runtime_reply_t reply;
        result = mailbox_receive(&reply_queue, &reply, UINT32_MAX);
        if (result != ERROR_CODE_OK && result != ERROR_CODE_TIMEOUT) {
            return result;
        }
        if (result == ERROR_CODE_OK && reply.request_id == command.request_id) {
            return reply.type == expected_reply ? ERROR_CODE_OK : ERROR_CODE_NOT_READY;
        }
    }
}

error_code_t runtime_start(void)
{
    error_code_t result = mailbox_init(&command_queue, &command_storage, 1U, sizeof(command_storage));
    if (result != ERROR_CODE_OK) {
        return result;
    }

    result = mailbox_init(&reply_queue, &reply_storage, 1U, sizeof(reply_storage));
    if (result != ERROR_CODE_OK) {
        return result;
    }

    result = rtos_task_init(&task);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    return rtos_task_create(&task, runtime_task, "runtime", task_stack, RUNTIME_STACK_WORDS,
                            NULL, RTOS_TASK_PRIORITY_LOW);
}

error_code_t runtime_activate(const runtime_config_t *config)
{
    if (config == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }

    const error_code_t result = request(SET_CONFIG, config, CONFIG_APPLIED);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    return runtime_set_performance(true);
}

error_code_t runtime_set_performance(bool enabled)
{
    return enabled ? request(ENABLE_PERFORMANCE, NULL, PERFORMANCE_ENABLED)
                   : request(DISABLE_PERFORMANCE, NULL, PERFORMANCE_DISABLED);
}
