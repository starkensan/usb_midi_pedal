#ifndef TEST_MOCK_HARDWARE_GPIO_H
#define TEST_MOCK_HARDWARE_GPIO_H

#include <stdbool.h>

typedef unsigned int uint;

#define GPIO_OUT true
#define GPIO_FUNC_UART 2U
#define GPIO_FUNC_I2C 3U

void gpio_set_function(uint gpio, uint function);
void gpio_init(uint gpio);
void gpio_put(uint gpio, bool value);
void gpio_set_dir(uint gpio, bool out);
void gpio_pull_up(uint gpio);

#endif /* TEST_MOCK_HARDWARE_GPIO_H */
