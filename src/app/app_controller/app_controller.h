#ifndef APP_APP_CONTROLLER_APP_CONTROLLER_H
#define APP_APP_CONTROLLER_APP_CONTROLLER_H

#include "app/settings_storage/settings_storage.h"
#include "app/ui/ui.h"
#include "error_code.h"

/* Start before the scheduler. A non-null storage workspace lives for the task lifetime. */
error_code_t app_controller_start(settings_storage_t *storage);

/* Task context only. The App Controller copies each message into its inbox. */
error_code_t app_controller_post_encoder_event(const ui_event_t *event, uint32_t timeout_ms);
error_code_t app_controller_post_ui_command(const ui_command_t *command);

#endif
