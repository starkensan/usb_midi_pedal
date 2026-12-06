#ifndef APP_RUNTIME_RUNTIME_H
#define APP_RUNTIME_RUNTIME_H

#include <stdint.h>

#include "error_code.h"
#include "lib/preset/preset.h"

typedef struct {
    uint8_t preset_number;
    device_settings_t device;
    preset_t preset;
} runtime_config_t;

/* Create the Runtime task before starting the scheduler. */
error_code_t runtime_start(void);

/* Called by the App Controller task. Returns after both requests are acknowledged. */
error_code_t runtime_activate(const runtime_config_t *config);

/* Task context only. Enqueue switch 1 without blocking while performance is enabled. */
error_code_t runtime_post_footswitch_press(uint8_t switch_index);

#endif
