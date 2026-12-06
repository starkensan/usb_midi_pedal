#ifndef TEST_MOCK_PICO_STDLIB_H
#define TEST_MOCK_PICO_STDLIB_H

#include <stdint.h>
#include "hardware/i2c.h"

absolute_time_t make_timeout_time_us(uint64_t us);
void sleep_ms(uint32_t ms);

#endif
