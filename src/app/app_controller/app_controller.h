#ifndef APP_APP_CONTROLLER_APP_CONTROLLER_H
#define APP_APP_CONTROLLER_APP_CONTROLLER_H

#include "error_code.h"

/* Start the App Controller and Runtime before starting the scheduler. */
error_code_t app_controller_start(void);

#endif
