#ifndef TEST_MOCK_HARDWARE_UART_H
#define TEST_MOCK_HARDWARE_UART_H

#include <stddef.h>
#include <stdint.h>

typedef struct uart_inst uart_inst_t;

#define uart0 ((uart_inst_t *)0)
extern uart_inst_t test_uart1;
#define uart1 (&test_uart1)

#define UART_PARITY_NONE 0

unsigned int uart_init(uart_inst_t *uart, unsigned int baud_rate);
void uart_set_format(uart_inst_t *uart, unsigned int data_bits, unsigned int stop_bits, int parity);
void uart_write_blocking(uart_inst_t *uart, const uint8_t *bytes, size_t length);
void uart_tx_wait_blocking(uart_inst_t *uart);

#endif /* TEST_MOCK_HARDWARE_UART_H */
