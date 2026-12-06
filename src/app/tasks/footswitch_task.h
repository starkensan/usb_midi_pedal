#ifndef APP_TASKS_FOOTSWITCH_TASK_H
#define APP_TASKS_FOOTSWITCH_TASK_H

#include "error_code.h"

/* Create the task before starting the scheduler, after Runtime and MCP23017 initialization. */
error_code_t footswitch_task_start(void);

#endif
