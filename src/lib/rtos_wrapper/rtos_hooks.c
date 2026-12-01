#include "FreeRTOS.h"
#include "task.h"

#include <stdbool.h>

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name)
{
    (void)task;
    (void)task_name;

    taskDISABLE_INTERRUPTS();

    volatile bool halt = true;
    while (halt) {
    }
}
