#ifndef APP_APP_CONTROLLER_SETTINGS_UI_H
#define APP_APP_CONTROLLER_SETTINGS_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "app/ui/ui.h"
#include "settings_manager.h"

typedef struct {
    int32_t value;
    int32_t minimum;
    int32_t maximum;
} settings_ui_range_t;

bool settings_ui_read(const settings_manager_t *manager, uint8_t edited_preset,
                      ui_parameter_ref_t target, settings_ui_range_t *range);
bool settings_ui_write(settings_manager_t *manager, uint8_t *edited_preset,
                       ui_parameter_ref_t target, int32_t value);

#endif
