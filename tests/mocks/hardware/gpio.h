#ifndef TEST_MOCK_HARDWARE_GPIO_H
#define TEST_MOCK_HARDWARE_GPIO_H

#include <stdbool.h>
#include <stdint.h>

typedef unsigned int uint;
typedef void (*gpio_irq_callback_t)(uint gpio, uint32_t events);

#define GPIO_IN false
#define GPIO_OUT true
#define GPIO_FUNC_UART 2U
#define GPIO_FUNC_I2C 3U
#define GPIO_IRQ_EDGE_FALL 4U
#define GPIO_IRQ_EDGE_RISE 8U

void gpio_set_function(uint gpio, uint function);
void gpio_init(uint gpio);
void gpio_put(uint gpio, bool value);
void gpio_set_dir(uint gpio, bool out);
void gpio_pull_up(uint gpio);
bool gpio_get(uint gpio);
uint32_t gpio_get_all(void);
void gpio_set_irq_enabled(uint gpio, uint32_t event_mask, bool enabled);
void gpio_set_irq_enabled_with_callback(uint gpio, uint32_t event_mask, bool enabled,
                                        gpio_irq_callback_t callback);

#endif /* TEST_MOCK_HARDWARE_GPIO_H */
