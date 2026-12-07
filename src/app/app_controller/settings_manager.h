#ifndef APP_APP_CONTROLLER_SETTINGS_MANAGER_H
#define APP_APP_CONTROLLER_SETTINGS_MANAGER_H

#include "error_code.h"
#include "lib/preset/preset.h"

/* Save synchronously and retain the previous durable settings on failure.
 * Do not retain the settings pointer or reenter the manager. */
typedef error_code_t (*settings_save_fn)(void *context, const pedal_settings_t *settings);

/* Caller-owned storage. Initialize before use and serialize all access.
 * Modify fields through the API. */
typedef struct {
    pedal_settings_t committed;
    pedal_settings_t draft;
    settings_save_fn save;
    void *save_context;
} settings_manager_t;

/* Missing or invalid loaded settings select factory defaults. */
void settings_manager_init(settings_manager_t *manager, const pedal_settings_t *loaded,
                           settings_save_fn save, void *save_context);

/* Borrowed references remain valid while the manager lives. */
const pedal_settings_t *settings_manager_get_committed(const settings_manager_t *manager);
const pedal_settings_t *settings_manager_get_draft(const settings_manager_t *manager);

error_code_t settings_manager_set_device(settings_manager_t *manager,
                                         const device_settings_t *settings);
/* Preset numbers start at 1. */
error_code_t settings_manager_set_preset(settings_manager_t *manager, unsigned preset_number,
                                         const preset_t *preset);
void settings_manager_discard(settings_manager_t *manager);
error_code_t settings_manager_save(settings_manager_t *manager);
error_code_t settings_manager_factory_reset(settings_manager_t *manager);

#endif
