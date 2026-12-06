#include "ui_task.h"

#include "app/ui/ui_renderer.h"
#include "lib/graphics/canvas.h"
#include "lib/graphics/framebuffer.h"
#include "lib/rtos_wrapper/delay.h"
#include "lib/rtos_wrapper/event_flags.h"
#include "lib/rtos_wrapper/mailbox.h"
#include "lib/rtos_wrapper/rtos_task.h"

enum {
    UI_TASK_STACK_WORDS = 512,
    UI_EVENT_CAPACITY = 8,
    UI_COMMAND_CAPACITY = 4,
    UI_MAIL_AVAILABLE = 1,
    /* Leave one tick of margin to keep the 30 Hz cap between tick boundaries. */
    UI_FRAME_INTERVAL_MS = 35,
    UI_DISPLAY_RETRY_MS = 250,
};

typedef struct {
    rtos_task_t task;
    rtos_stack_word_t stack[UI_TASK_STACK_WORDS];
    mailbox_t events;
    mailbox_t commands;
    mailbox_t status;
    event_flags_t wake;
    ui_event_t event_storage[UI_EVENT_CAPACITY];
    ui_command_t command_storage[UI_COMMAND_CAPACITY];
    ui_status_t status_storage;
    ui_t ui;
    framebuffer_t framebuffer;
    const display_driver_t *driver;
    bool controller_connected;
    bool started;
} ui_task_context_t;

static ui_task_context_t ui_task_state;

static void process_mail(ui_task_context_t *context)
{
    ui_status_t status;
    if (mailbox_receive(&context->status, &status, 0U) == ERROR_CODE_OK) {
        ui_set_status(&context->ui, &status);
    }

    for (size_t index = 0U; index < UI_EVENT_CAPACITY; ++index) {
        ui_event_t event;
        if (mailbox_receive(&context->events, &event, 0U) != ERROR_CODE_OK) {
            break;
        }

        ui_command_t command;
        ui_handle_event(&context->ui, &event, &command);
        if (command.kind != UI_COMMAND_NONE
            && (!context->controller_connected
                || mailbox_send(&context->commands, &command, 0U) != ERROR_CODE_OK)) {
            const ui_event_t rejected = {
                .kind = UI_EVENT_REPLY,
                .data.reply = {
                    .request_id = command.request_id,
                    .success = false,
                    .delivery_failed = true,
                },
            };
            ui_handle_event(&context->ui, &rejected, &command);
        }
    }
}

static void run_ui(void *parameter)
{
    ui_task_context_t *const context = parameter;
    const display_driver_t *const driver = context->driver;
    ui_t *const ui = &context->ui;
    framebuffer_t *const framebuffer = &context->framebuffer;
    canvas_t canvas;
    canvas_init(&canvas, framebuffer);
    ui_init(ui);

    bool display_ready = false;
    rtos_time_t last_attempt = rtos_time_now();
    uint32_t minimum_interval_ms = 0U;

    for (;;) {
        process_mail(context);

        uint32_t wait_ms = UINT32_MAX;
        if (ui_needs_redraw(ui)) {
            const uint32_t elapsed_ms = rtos_time_elapsed_ms(last_attempt);
            if (elapsed_ms < minimum_interval_ms) {
                wait_ms = minimum_interval_ms - elapsed_ms;
            } else {
                if (!display_ready) {
                    display_ready = driver->init();
                }
                if (display_ready) {
                    framebuffer_clear(framebuffer);
                    ui_render(&canvas, ui);
                    last_attempt = rtos_time_now();
                    display_ready = driver->flush(framebuffer_data(framebuffer), framebuffer_size(framebuffer));
                }

                if (display_ready) {
                    ui_mark_drawn(ui);
                    minimum_interval_ms = UI_FRAME_INTERVAL_MS;
                } else {
                    last_attempt = rtos_time_now();
                    minimum_interval_ms = UI_DISPLAY_RETRY_MS;
                    wait_ms = UI_DISPLAY_RETRY_MS;
                }
            }
        }

        event_flags_bits_t observed;
        (void)event_flags_wait(&context->wake, UI_MAIL_AVAILABLE, false, true, wait_ms, &observed);
    }
}

bool ui_task_start(const display_driver_t *driver, bool controller_connected)
{
    if (ui_task_state.started || driver == NULL || driver->init == NULL || driver->flush == NULL) {
        return false;
    }

    if (mailbox_init(&ui_task_state.events, ui_task_state.event_storage, UI_EVENT_CAPACITY,
                     sizeof(ui_event_t)) != ERROR_CODE_OK
        || mailbox_init(&ui_task_state.commands, ui_task_state.command_storage, UI_COMMAND_CAPACITY,
                        sizeof(ui_command_t)) != ERROR_CODE_OK
        || mailbox_init(&ui_task_state.status, &ui_task_state.status_storage, 1U,
                        sizeof(ui_status_t)) != ERROR_CODE_OK
        || event_flags_init(&ui_task_state.wake) != ERROR_CODE_OK
        || rtos_task_init(&ui_task_state.task) != ERROR_CODE_OK) {
        return false;
    }

    ui_task_state.driver = driver;
    ui_task_state.controller_connected = controller_connected;
    ui_task_state.started = rtos_task_create(&ui_task_state.task, run_ui, "ui", ui_task_state.stack,
                                           UI_TASK_STACK_WORDS, &ui_task_state,
                                           RTOS_TASK_PRIORITY_BACKGROUND) == ERROR_CODE_OK;
    return ui_task_state.started;
}

error_code_t ui_task_post_event(const ui_event_t *event, uint32_t timeout_ms)
{
    if (!ui_task_state.started) {
        return ERROR_CODE_NOT_READY;
    }

    const error_code_t result = mailbox_send(&ui_task_state.events, event, timeout_ms);
    if (result == ERROR_CODE_OK) {
        (void)event_flags_set(&ui_task_state.wake, UI_MAIL_AVAILABLE);
    }
    return result;
}

error_code_t ui_task_receive_command(ui_command_t *command, uint32_t timeout_ms)
{
    if (!ui_task_state.started || !ui_task_state.controller_connected) {
        return ERROR_CODE_NOT_READY;
    }
    return mailbox_receive(&ui_task_state.commands, command, timeout_ms);
}

error_code_t ui_task_publish_status(const ui_status_t *status)
{
    if (!ui_task_state.started) {
        return ERROR_CODE_NOT_READY;
    }

    const error_code_t result = mailbox_overwrite(&ui_task_state.status, status);
    if (result == ERROR_CODE_OK) {
        (void)event_flags_set(&ui_task_state.wake, UI_MAIL_AVAILABLE);
    }
    return result;
}
