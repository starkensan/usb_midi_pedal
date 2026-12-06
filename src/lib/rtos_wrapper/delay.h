#ifndef LIB_RTOS_WRAPPER_DELAY_H
#define LIB_RTOS_WRAPPER_DELAY_H

#include <stdint.h>

#include "FreeRTOS.h"
#include "error_code.h"

typedef TickType_t rtos_time_t;

typedef struct {
    TickType_t last_wake_time;
} rtos_periodic_delay_t;

error_code_t rtos_delay_ms(uint32_t delay_ms);
error_code_t rtos_periodic_delay_init(rtos_periodic_delay_t *delay);
error_code_t rtos_periodic_delay_wait(rtos_periodic_delay_t *delay, uint32_t period_ms);
rtos_time_t rtos_time_now(void);
/* Use within one full tick-counter cycle from start. */
uint32_t rtos_time_elapsed_ms(rtos_time_t start);

#endif /* LIB_RTOS_WRAPPER_DELAY_H */
