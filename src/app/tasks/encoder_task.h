#ifndef USB_MIDI_PEDAL_ENCODER_TASK_H
#define USB_MIDI_PEDAL_ENCODER_TASK_H

#include <stdbool.h>
#include <stdint.h>

#include "app/ui/ui.h"
#include "error_code.h"

/* Called in task context with timeout_ms set to zero. Copy the event before returning. */
typedef error_code_t (*encoder_event_sink_t)(const ui_event_t *event, uint32_t timeout_ms);

/* Start once before the scheduler, after setting up the event destination. */
bool encoder_task_start(encoder_event_sink_t sink);

#endif
