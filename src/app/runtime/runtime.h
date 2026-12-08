#ifndef APP_RUNTIME_RUNTIME_H
#define APP_RUNTIME_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>

#include "error_code.h"
#include "lib/preset/preset.h"

typedef struct {
    uint8_t preset_number;
    device_settings_t device;
    preset_t preset;
} runtime_config_t;

typedef struct {
    uint8_t preset_number;
    uint8_t program;
    bool midi_error;
} runtime_status_t;

/* Invoked in the Runtime task. Copy the snapshot without blocking if needed. */
typedef void (*runtime_status_sink_t)(const runtime_status_t *status);

/* Create the Runtime task before starting the scheduler. The sink is optional. */
error_code_t runtime_start(runtime_status_sink_t sink);

/* Called by the App Controller task. Returns after both requests are acknowledged. */
error_code_t runtime_activate(const runtime_config_t *config);

/* Called by the App Controller after activation. Reuses the active settings. */
error_code_t runtime_set_performance(bool enabled);

/* Task context only. Enqueue a zero-based switch index while performance is enabled. */
error_code_t runtime_post_footswitch_press(uint8_t switch_index);

#endif
