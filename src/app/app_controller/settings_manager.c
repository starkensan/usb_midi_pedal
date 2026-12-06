#include "settings_manager.h"

#include <stddef.h>

void settings_manager_init(settings_manager_t *manager, const pedal_settings_t *loaded,
                           settings_save_fn save, void *save_context)
{
    manager->committed = pedal_settings_is_valid(loaded) ? *loaded : *pedal_settings_defaults();
    manager->draft = manager->committed;
    manager->save = save;
    manager->save_context = save_context;
}

const pedal_settings_t *settings_manager_get_committed(const settings_manager_t *manager)
{
    return &manager->committed;
}

const pedal_settings_t *settings_manager_get_draft(const settings_manager_t *manager)
{
    return &manager->draft;
}

error_code_t settings_manager_set_device(settings_manager_t *manager,
                                         const device_settings_t *settings)
{
    if (settings == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (!device_settings_is_valid(settings)) {
        return ERROR_CODE_OUT_OF_RANGE;
    }

    manager->draft.device = *settings;
    return ERROR_CODE_OK;
}

error_code_t settings_manager_set_preset(settings_manager_t *manager, unsigned preset_number,
                                         const preset_t *preset)
{
    if (preset == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (preset_number == 0U || preset_number > PRESET_COUNT || !preset_is_valid(preset)) {
        return ERROR_CODE_OUT_OF_RANGE;
    }

    manager->draft.presets[preset_number - 1U] = *preset;
    return ERROR_CODE_OK;
}

void settings_manager_discard(settings_manager_t *manager)
{
    manager->draft = manager->committed;
}

static error_code_t save_settings(settings_manager_t *manager, const pedal_settings_t *settings)
{
    if (manager->save == NULL) {
        return ERROR_CODE_NOT_READY;
    }

    const error_code_t result = manager->save(manager->save_context, settings);
    if (result == ERROR_CODE_OK) {
        manager->committed = *settings;
        manager->draft = manager->committed;
    }
    return result;
}

error_code_t settings_manager_save(settings_manager_t *manager)
{
    return save_settings(manager, &manager->draft);
}

error_code_t settings_manager_factory_reset(settings_manager_t *manager)
{
    return save_settings(manager, pedal_settings_defaults());
}
