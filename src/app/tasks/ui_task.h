#ifndef USB_MIDI_PEDAL_UI_TASK_H
#define USB_MIDI_PEDAL_UI_TASK_H

#include <stdbool.h>
#include <stdint.h>

#include "app/ui/ui.h"
#include "drivers/display/display.h"
#include "error_code.h"

/* Start before the scheduler, with a driver that lives for the entire task.
 * Set controller_connected when a task can consume commands and reply. */
bool ui_task_start(const display_driver_t *driver, bool controller_connected);

/* Task context only. Events and commands are delivered in FIFO order. */
error_code_t ui_task_post_event(const ui_event_t *event, uint32_t timeout_ms);
error_code_t ui_task_receive_command(ui_command_t *command, uint32_t timeout_ms);

/* Task context only. Replaces any status snapshot that has not been read. */
error_code_t ui_task_publish_status(const ui_status_t *status);

#endif
