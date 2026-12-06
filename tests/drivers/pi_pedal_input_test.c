#include <string.h>

#include "drivers/expression/mcp3421.h"
#include "drivers/footswitch/pi_pedal_footswitch.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/error.h"
#include "pico/stdlib.h"
#include "unity.h"

static uint32_t initialized_pins;
static uint32_t input_pins;
static uint32_t pullup_pins;
static uint32_t i2c_pins;
static uint32_t gpio_levels;
static int write_result;
static int read_result;
static uint8_t response[3];

void setUp(void)
{
    initialized_pins = 0u;
    input_pins = 0u;
    pullup_pins = 0u;
    i2c_pins = 0u;
    gpio_levels = UINT32_MAX;
    write_result = 1;
    read_result = 3;
    response[0] = 0u;
    response[1] = 0u;
    response[2] = 0x14u;
}

void tearDown(void)
{
}

void gpio_init(uint gpio)
{
    initialized_pins |= UINT32_C(1) << gpio;
}

void gpio_set_dir(uint gpio, bool out)
{
    TEST_ASSERT_FALSE(out);
    input_pins |= UINT32_C(1) << gpio;
}

void gpio_pull_up(uint gpio)
{
    pullup_pins |= UINT32_C(1) << gpio;
}

uint32_t gpio_get_all(void)
{
    return gpio_levels;
}

void gpio_set_function(uint gpio, uint function)
{
    TEST_ASSERT_EQUAL_UINT(GPIO_FUNC_I2C, function);
    i2c_pins |= UINT32_C(1) << gpio;
}

unsigned int i2c_init(i2c_inst_t *i2c, unsigned int baudrate)
{
    TEST_ASSERT_EQUAL_PTR(i2c1, i2c);
    TEST_ASSERT_EQUAL_UINT(100000u, baudrate);
    return baudrate;
}

absolute_time_t make_timeout_time_us(uint64_t us)
{
    TEST_ASSERT_EQUAL_UINT(5000u, us);
    return 12345u;
}

int i2c_write_blocking_until(i2c_inst_t *i2c, uint8_t address, const uint8_t *data,
                             size_t length, bool nostop, absolute_time_t until)
{
    TEST_ASSERT_EQUAL_PTR(i2c1, i2c);
    TEST_ASSERT_EQUAL_HEX8(0x68u, address);
    TEST_ASSERT_EQUAL_UINT(1u, length);
    TEST_ASSERT_EQUAL_HEX8(0x14u, data[0]);
    TEST_ASSERT_FALSE(nostop);
    TEST_ASSERT_EQUAL_UINT(12345u, until);
    return write_result;
}

int i2c_read_blocking_until(i2c_inst_t *i2c, uint8_t address, uint8_t *data,
                            size_t length, bool nostop, absolute_time_t until)
{
    TEST_ASSERT_EQUAL_PTR(i2c1, i2c);
    TEST_ASSERT_EQUAL_HEX8(0x68u, address);
    TEST_ASSERT_EQUAL_UINT(sizeof(response), length);
    TEST_ASSERT_FALSE(nostop);
    TEST_ASSERT_EQUAL_UINT(12345u, until);
    if (read_result > 0) {
        memcpy(data, response, (size_t)read_result);
    }
    return read_result;
}

static void test_footswitch_order_and_polarity(void)
{
    static const uint pins[] = {13u, 14u, 10u, 9u, 12u, 11u};
    uint32_t pressed = 0u;

    TEST_ASSERT_EQUAL_INT(ERROR_CODE_NOT_READY, pi_pedal_footswitch_driver.read(&pressed));
    TEST_ASSERT_EQUAL_UINT(6u, pi_pedal_footswitch_driver.switch_count);
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, pi_pedal_footswitch_driver.init());
    TEST_ASSERT_EQUAL_HEX32(0x7e00u, initialized_pins);
    TEST_ASSERT_EQUAL_HEX32(initialized_pins, input_pins);
    TEST_ASSERT_EQUAL_HEX32(initialized_pins, pullup_pins);

    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, pi_pedal_footswitch_driver.read(&pressed));
    TEST_ASSERT_EQUAL_HEX32(0u, pressed);
    for (size_t index = 0; index < sizeof(pins) / sizeof(pins[0]); ++index) {
        gpio_levels = ~(UINT32_C(1) << pins[index]);
        TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, pi_pedal_footswitch_driver.read(&pressed));
        TEST_ASSERT_EQUAL_HEX32(UINT32_C(1) << index, pressed);
    }

    TEST_ASSERT_EQUAL_INT(ERROR_CODE_INVALID_ARGUMENT, pi_pedal_footswitch_driver.read(NULL));
}

static void test_mcp3421_initialization_failure_and_retry(void)
{
    uint32_t sample = 789u;

    write_result = PICO_ERROR_TIMEOUT;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_TIMEOUT, pi_pedal_mcp3421_driver.init());
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_NOT_READY, pi_pedal_mcp3421_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(789u, sample);

    write_result = 0;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_IO, pi_pedal_mcp3421_driver.init());
    write_result = PICO_ERROR_GENERIC;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_IO, pi_pedal_mcp3421_driver.init());

    write_result = 1;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, pi_pedal_mcp3421_driver.init());
    TEST_ASSERT_EQUAL_HEX32(0xcu, i2c_pins);
    TEST_ASSERT_EQUAL_HEX32(i2c_pins, pullup_pins);
}

static void test_mcp3421_sample_conversion(void)
{
    uint32_t sample = UINT32_MAX;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, pi_pedal_mcp3421_driver.init());

    response[1] = 1u;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, pi_pedal_mcp3421_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(250u, sample);

    response[0] = 0x1fu;
    response[1] = 0xffu;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, pi_pedal_mcp3421_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(2047750u, sample);

    response[0] = 0xffu;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, pi_pedal_mcp3421_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(0u, sample);
}

static void test_mcp3421_unavailable_sample_preserves_output(void)
{
    uint32_t sample = 789u;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, pi_pedal_mcp3421_driver.init());
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_INVALID_ARGUMENT, pi_pedal_mcp3421_driver.read(NULL));

    response[2] = 0x94u;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_NOT_READY, pi_pedal_mcp3421_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(789u, sample);

    response[2] = 0x10u;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_IO, pi_pedal_mcp3421_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(789u, sample);

    read_result = 2;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_IO, pi_pedal_mcp3421_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(789u, sample);

    read_result = PICO_ERROR_TIMEOUT;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_TIMEOUT, pi_pedal_mcp3421_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(789u, sample);

    read_result = PICO_ERROR_GENERIC;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_IO, pi_pedal_mcp3421_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(789u, sample);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_footswitch_order_and_polarity);
    RUN_TEST(test_mcp3421_initialization_failure_and_retry);
    RUN_TEST(test_mcp3421_sample_conversion);
    RUN_TEST(test_mcp3421_unavailable_sample_preserves_output);
    return UNITY_END();
}
