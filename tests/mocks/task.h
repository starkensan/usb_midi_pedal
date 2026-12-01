#ifndef TEST_MOCK_TASK_H
#define TEST_MOCK_TASK_H

#include "FreeRTOS.h"

typedef struct {
    uint32_t unused;
} StaticTask_t;

typedef void *TaskHandle_t;
typedef void (*TaskFunction_t)(void *parameter);

#define taskSCHEDULER_NOT_STARTED ((BaseType_t)0)
#define taskSCHEDULER_SUSPENDED ((BaseType_t)1)
#define taskSCHEDULER_RUNNING ((BaseType_t)2)
#define tskIDLE_PRIORITY ((UBaseType_t)0U)

TaskHandle_t xTaskCreateStatic(TaskFunction_t entry,
                               const char *name,
                               configSTACK_DEPTH_TYPE stack_depth,
                               void *parameter,
                               UBaseType_t priority,
                               StackType_t *stack_buffer,
                               StaticTask_t *task_buffer);
void vTaskStartScheduler(void);
void vTaskDelete(TaskHandle_t task);
TaskHandle_t xTaskGetCurrentTaskHandle(void);
BaseType_t xTaskGetSchedulerState(void);
void vTaskDelay(TickType_t ticks);
TickType_t xTaskGetTickCount(void);
void vTaskDelayUntil(TickType_t *previous_wake_time, TickType_t increment);

#endif /* TEST_MOCK_TASK_H */
