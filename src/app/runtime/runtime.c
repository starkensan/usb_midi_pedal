#include "runtime.h"

#include <stdatomic.h>

#include "drivers/usb_midi/usb_midi.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/mailbox.h"
#include "lib/rtos_wrapper/rtos_task.h"

enum {
    RUNTIME_STACK_WORDS = 256,
    RUNTIME_REQUEST_TIMEOUT_MS = 1000,
    RUNTIME_COMMAND_WAIT_MS = 2,
    FOOTSWITCH_EVENT_CAPACITY = 12,
    MIDI_CHANNEL_COUNT = 16,
    MIDI_PROGRAM_MAX = 127,
};

typedef enum {
    SET_CONFIG,
    ENABLE_PERFORMANCE,
} command_type_t;

typedef enum {
    CONFIG_APPLIED,
    PERFORMANCE_ENABLED,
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

typedef struct {
    uint32_t generation;
} runtime_footswitch_event_t;

static mailbox_t command_queue;
static mailbox_t reply_queue;
static mailbox_t footswitch_queue;
static runtime_command_t command_storage;
static runtime_reply_t reply_storage;
static runtime_footswitch_event_t footswitch_storage[FOOTSWITCH_EVENT_CAPACITY];
/* Zero means disabled. Runtime alone publishes new generations. */
static _Atomic(uint32_t) active_generation;
static rtos_task_t task;
static rtos_stack_word_t task_stack[RUNTIME_STACK_WORDS];

static void send_switch_program_change(const runtime_config_t *config)
{
    const footswitch_assignment_t *assignment = &config->preset.switches[0];
    if (assignment->action != FOOTSWITCH_PC_ABSOLUTE || assignment->number > MIDI_PROGRAM_MAX
        || config->device.midi_channel == 0U || config->device.midi_channel > MIDI_CHANNEL_COUNT
        || (config->device.output != MIDI_OUTPUT_USB && config->device.output != MIDI_OUTPUT_BOTH)) {
        return;
    }

    if (!usb_midi_send_program_change((uint8_t)(config->device.midi_channel - 1U), assignment->number)) {
        LOG_WARN("USB MIDI Program Change send failed");
    }
}

static void runtime_task(void *parameter)
{
    (void)parameter;
    runtime_config_t config = {0};
    runtime_mode_t mode = RUNTIME_UNCONFIGURED;
    uint32_t generation = 0U;

    for (;;) {
        runtime_command_t command;
        if (mailbox_receive(&command_queue, &command, RUNTIME_COMMAND_WAIT_MS) == ERROR_CODE_OK) {
            runtime_reply_t reply = {
                .type = RUNTIME_ERROR,
                .request_id = command.request_id,
            };

            switch (command.type) {
            case SET_CONFIG:
                if (command.config.preset_number != 0U) {
                    atomic_store_explicit(&active_generation, 0U, memory_order_relaxed);
                    config = command.config;
                    mode = RUNTIME_READY;
                    reply.type = CONFIG_APPLIED;
                }
                break;
            case ENABLE_PERFORMANCE:
                if (mode != RUNTIME_UNCONFIGURED && config.preset_number != 0U) {
                    if (++generation == 0U) {
                        ++generation;
                    }
                    mode = RUNTIME_PERFORMANCE_ENABLED;
                    atomic_store_explicit(&active_generation, generation, memory_order_relaxed);
                    reply.type = PERFORMANCE_ENABLED;
                }
                break;
            }

            (void)mailbox_send(&reply_queue, &reply, RUNTIME_REQUEST_TIMEOUT_MS);
        }

        runtime_footswitch_event_t event;
        if (mailbox_receive(&footswitch_queue, &event, 0U) == ERROR_CODE_OK
            && mode == RUNTIME_PERFORMANCE_ENABLED && event.generation == generation) {
            send_switch_program_change(&config);
        }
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

    runtime_reply_t reply;
    result = mailbox_receive(&reply_queue, &reply, RUNTIME_REQUEST_TIMEOUT_MS);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    return reply.request_id == command.request_id && reply.type == expected_reply
               ? ERROR_CODE_OK
               : ERROR_CODE_NOT_READY;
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

    result = mailbox_init(&footswitch_queue, footswitch_storage, FOOTSWITCH_EVENT_CAPACITY,
                          sizeof(footswitch_storage[0]));
    if (result != ERROR_CODE_OK) {
        return result;
    }
    atomic_store_explicit(&active_generation, 0U, memory_order_relaxed);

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

    return request(ENABLE_PERFORMANCE, NULL, PERFORMANCE_ENABLED);
}

error_code_t runtime_post_footswitch_press(uint8_t switch_index)
{
    if (switch_index != 0U) {
        return ERROR_CODE_OUT_OF_RANGE;
    }

    const runtime_footswitch_event_t event = {
        .generation = atomic_load_explicit(&active_generation, memory_order_relaxed),
    };
    if (event.generation == 0U) {
        return ERROR_CODE_NOT_READY;
    }

    return mailbox_send(&footswitch_queue, &event, 0U);
}
