#ifndef USB_MIDI_PEDAL_UI_TASK_H
#define USB_MIDI_PEDAL_UI_TASK_H

#include <stdbool.h>
#include <stdint.h>

#include "app/ui/ui.h"
#include "drivers/display/display.h"
#include "error_code.h"

/* Copy the command before returning. Do not block the UI task. */
typedef error_code_t (*ui_command_sink_t)(const ui_command_t *command);

/* Start before the scheduler, with a driver that lives for the entire task.
 * The sink may be NULL when no controller is connected. */
bool ui_task_start(const display_driver_t *driver, ui_command_sink_t command_sink);

/* Task context only. Events are delivered in FIFO order. */
error_code_t ui_task_post_event(const ui_event_t *event, uint32_t timeout_ms);

/* Task context only. Replaces any status snapshot that has not been read. */
error_code_t ui_task_publish_status(const ui_status_t *status);

#endif
