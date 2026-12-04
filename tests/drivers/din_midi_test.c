#include <string.h>

#include "drivers/din_midi/din_midi.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "unity.h"

struct uart_inst {
    uint8_t unused;
};

uart_inst_t test_uart1;

static unsigned int actual_baud_rate;
static uint8_t sent_bytes[3];
static size_t sent_length;
static unsigned int wait_count;

unsigned int uart_init(uart_inst_t *uart, unsigned int baud_rate)
{
    TEST_ASSERT_EQUAL_PTR(uart1, uart);
    TEST_ASSERT_EQUAL_UINT(31250U, baud_rate);
    return actual_baud_rate;
}

void uart_set_format(uart_inst_t *uart, unsigned int data_bits, unsigned int stop_bits, int parity)
{
    TEST_ASSERT_EQUAL_PTR(uart1, uart);
    TEST_ASSERT_EQUAL_UINT(8U, data_bits);
    TEST_ASSERT_EQUAL_UINT(1U, stop_bits);
    TEST_ASSERT_EQUAL_INT(UART_PARITY_NONE, parity);
}

void gpio_set_function(uint gpio, uint function)
{
    TEST_ASSERT_EQUAL_UINT(4U, gpio);
    TEST_ASSERT_EQUAL_UINT(GPIO_FUNC_UART, function);
}

void uart_write_blocking(uart_inst_t *uart, const uint8_t *bytes, size_t length)
{
    TEST_ASSERT_EQUAL_PTR(uart1, uart);
    TEST_ASSERT_TRUE(length <= sizeof(sent_bytes));
    memcpy(sent_bytes, bytes, length);
    sent_length = length;
}

void uart_tx_wait_blocking(uart_inst_t *uart)
{
    TEST_ASSERT_EQUAL_PTR(uart1, uart);
    TEST_ASSERT_NOT_EQUAL(0U, sent_length);
    ++wait_count;
}

void setUp(void)
{
    actual_baud_rate = 31250U;
    sent_length = 0U;
    wait_count = 0U;
}

void tearDown(void)
{
    actual_baud_rate = 0U;
    TEST_ASSERT_FALSE(din_midi_init());
}

static void test_rejects_messages_before_initialization(void)
{
    TEST_ASSERT_FALSE(din_midi_send_program_change(0U, 0U));
    TEST_ASSERT_FALSE(din_midi_send_control_change(0U, 0U, 0U));
    TEST_ASSERT_EQUAL_UINT(0U, sent_length);
    TEST_ASSERT_EQUAL_UINT(0U, wait_count);
}

static void test_rejects_out_of_range_messages(void)
{
    TEST_ASSERT_TRUE(din_midi_init());
    TEST_ASSERT_FALSE(din_midi_send_program_change(16U, 0U));
    TEST_ASSERT_FALSE(din_midi_send_program_change(0U, 128U));
    TEST_ASSERT_FALSE(din_midi_send_control_change(16U, 0U, 0U));
    TEST_ASSERT_FALSE(din_midi_send_control_change(0U, 128U, 0U));
    TEST_ASSERT_FALSE(din_midi_send_control_change(0U, 0U, 128U));
    TEST_ASSERT_EQUAL_UINT(0U, sent_length);
    TEST_ASSERT_EQUAL_UINT(0U, wait_count);
}

static void test_sends_program_change_and_waits(void)
{
    const uint8_t expected[] = {0xCFU, 127U};

    TEST_ASSERT_TRUE(din_midi_init());
    TEST_ASSERT_TRUE(din_midi_send_program_change(15U, 127U));
    TEST_ASSERT_EQUAL_UINT(sizeof(expected), sent_length);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, sent_bytes, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT(1U, wait_count);
}

static void test_sends_control_change_and_waits(void)
{
    const uint8_t expected[] = {0xB3U, 11U, 100U};

    TEST_ASSERT_TRUE(din_midi_init());
    TEST_ASSERT_TRUE(din_midi_send_control_change(3U, 11U, 100U));
    TEST_ASSERT_EQUAL_UINT(sizeof(expected), sent_length);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, sent_bytes, sizeof(expected));
    TEST_ASSERT_EQUAL_UINT(1U, wait_count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rejects_messages_before_initialization);
    RUN_TEST(test_rejects_out_of_range_messages);
    RUN_TEST(test_sends_program_change_and_waits);
    RUN_TEST(test_sends_control_change_and_waits);
    return UNITY_END();
}
