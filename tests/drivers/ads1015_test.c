#include <stddef.h>

#include "drivers/expression/ads1015.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/sync.h"
#include "pico/error.h"
#include "unity.h"

enum {
    READY_PIN = 6,
    ADC_ADDRESS = 0x48,
    I2C_TIMEOUT_US = 10000,
};

static const uint8_t expected_config_writes[][3] = {
    {0x02, 0x00, 0x00},
    {0x03, 0x80, 0x00},
    {0x01, 0xc2, 0x80},
};

static gpio_irq_callback_t ready_callback;
static bool ready_irq_enabled;
static unsigned int config_writes;
static unsigned int conversion_selects;
static unsigned int conversion_reads;
static int config_result;
static int select_result;
static int read_result;
static uint16_t conversion_register;
static bool ready_during_read;

void setUp(void)
{
    ready_callback = NULL;
    ready_irq_enabled = false;
    config_writes = 0u;
    conversion_selects = 0u;
    conversion_reads = 0u;
    config_result = 3;
    select_result = 1;
    read_result = 2;
    conversion_register = 0u;
    ready_during_read = false;
}

void tearDown(void)
{
}

void gpio_init(uint gpio)
{
    TEST_ASSERT_EQUAL_UINT(READY_PIN, gpio);
}

void gpio_set_dir(uint gpio, bool out)
{
    TEST_ASSERT_EQUAL_UINT(READY_PIN, gpio);
    TEST_ASSERT_EQUAL_INT(GPIO_IN, out);
}

void gpio_pull_up(uint gpio)
{
    TEST_ASSERT_EQUAL_UINT(READY_PIN, gpio);
}

void gpio_set_irq_enabled(uint gpio, uint32_t event_mask, bool enabled)
{
    TEST_ASSERT_EQUAL_UINT(READY_PIN, gpio);
    TEST_ASSERT_EQUAL_UINT32(GPIO_IRQ_EDGE_FALL, event_mask);
    ready_irq_enabled = enabled;
}

void gpio_set_irq_enabled_with_callback(uint gpio, uint32_t event_mask, bool enabled,
                                        gpio_irq_callback_t callback)
{
    gpio_set_irq_enabled(gpio, event_mask, enabled);
    ready_callback = callback;
}

uint32_t save_and_disable_interrupts(void)
{
    return 1u;
}

void restore_interrupts(uint32_t status)
{
    TEST_ASSERT_EQUAL_UINT32(1u, status);
}

int i2c_write_timeout_us(i2c_inst_t *i2c, uint8_t address, const uint8_t *data,
                         size_t length, bool nostop, unsigned int timeout_us)
{
    TEST_ASSERT_EQUAL_PTR(i2c1, i2c);
    TEST_ASSERT_EQUAL_HEX8(ADC_ADDRESS, address);
    TEST_ASSERT_EQUAL_UINT(I2C_TIMEOUT_US, timeout_us);

    if (length == 1u) {
        TEST_ASSERT_TRUE(nostop);
        TEST_ASSERT_EQUAL_HEX8(0x00u, data[0]);
        ++conversion_selects;
        return select_result;
    }

    TEST_ASSERT_FALSE(nostop);
    TEST_ASSERT_EQUAL_UINT(3u, length);
    TEST_ASSERT_LESS_THAN_UINT(3u, config_writes);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected_config_writes[config_writes], data, length);
    ++config_writes;
    return config_result;
}

int i2c_read_timeout_us(i2c_inst_t *i2c, uint8_t address, uint8_t *data,
                        size_t length, bool nostop, unsigned int timeout_us)
{
    TEST_ASSERT_EQUAL_PTR(i2c1, i2c);
    TEST_ASSERT_EQUAL_HEX8(ADC_ADDRESS, address);
    TEST_ASSERT_EQUAL_UINT(I2C_TIMEOUT_US, timeout_us);
    TEST_ASSERT_EQUAL_UINT(2u, length);
    TEST_ASSERT_FALSE(nostop);

    ++conversion_reads;
    if (read_result == (int)length) {
        data[0] = (uint8_t)(conversion_register >> 8);
        data[1] = (uint8_t)conversion_register;
    }
    if (ready_during_read) {
        ready_during_read = false;
        ready_callback(READY_PIN, GPIO_IRQ_EDGE_FALL);
    }
    return read_result;
}

static void init_driver(void)
{
    config_writes = 0u;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, tiny2040_ads1015_driver.init());
    TEST_ASSERT_EQUAL_UINT(3u, config_writes);
    TEST_ASSERT_TRUE(ready_irq_enabled);
    TEST_ASSERT_TRUE(ready_callback != NULL);
}

static void raise_data_ready(void)
{
    ready_callback(READY_PIN, GPIO_IRQ_EDGE_FALL);
}

static void test_failed_initialization_disables_irq_and_allows_retry(void)
{
    uint32_t sample = 789u;
    init_driver();
    raise_data_ready();

    config_writes = 0u;
    config_result = PICO_ERROR_TIMEOUT;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_TIMEOUT, tiny2040_ads1015_driver.init());
    TEST_ASSERT_EQUAL_UINT(1u, config_writes);
    TEST_ASSERT_FALSE(ready_irq_enabled);
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_NOT_READY, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT32(789u, sample);
    TEST_ASSERT_EQUAL_UINT(0u, conversion_selects);

    config_result = 3;
    init_driver();
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_NOT_READY, tiny2040_ads1015_driver.read(&sample));
}

static void test_only_ready_falling_edges_trigger_a_read(void)
{
    uint32_t sample = 789u;
    init_driver();

    ready_callback(READY_PIN, GPIO_IRQ_EDGE_RISE);
    ready_callback(READY_PIN + 1u, GPIO_IRQ_EDGE_FALL);
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_NOT_READY, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT32(789u, sample);
    TEST_ASSERT_EQUAL_UINT(0u, conversion_selects);
    TEST_ASSERT_EQUAL_UINT(0u, conversion_reads);

    raise_data_ready();
    raise_data_ready();
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_INVALID_ARGUMENT, tiny2040_ads1015_driver.read(NULL));
    TEST_ASSERT_EQUAL_UINT(0u, conversion_selects);
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT32(0u, sample);
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_NOT_READY, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(1u, conversion_selects);
    TEST_ASSERT_EQUAL_UINT(1u, conversion_reads);
}

static void assert_conversion(uint16_t register_value, uint32_t expected_uv)
{
    uint32_t sample = UINT32_MAX;
    conversion_register = register_value;
    raise_data_ready();
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT32(expected_uv, sample);
}

static void test_signed_samples_are_reported_in_microvolts(void)
{
    init_driver();

    assert_conversion(0x0010u, 2000u);
    assert_conversion(0x6720u, 3300000u);
    assert_conversion(0x7ff0u, 4094000u);
    assert_conversion(0x8000u, 0u);
    assert_conversion(0xfff0u, 0u);
}

static void test_transfer_errors_preserve_the_output(void)
{
    uint32_t sample = 789u;
    init_driver();

    select_result = PICO_ERROR_GENERIC;
    raise_data_ready();
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_IO, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT32(789u, sample);
    TEST_ASSERT_EQUAL_UINT(0u, conversion_reads);

    select_result = 1;
    read_result = 1;
    raise_data_ready();
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_IO, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT32(789u, sample);

    read_result = PICO_ERROR_TIMEOUT;
    raise_data_ready();
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_TIMEOUT, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT32(789u, sample);

    read_result = 2;
    assert_conversion(0x0020u, 4000u);
}

static void test_data_ready_during_transfer_is_preserved_for_the_next_read(void)
{
    uint32_t sample = 789u;
    init_driver();

    conversion_register = 0x0010u;
    ready_during_read = true;
    raise_data_ready();
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_NOT_READY, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT32(789u, sample);

    conversion_register = 0x0020u;
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_OK, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT32(4000u, sample);
    TEST_ASSERT_EQUAL_INT(ERROR_CODE_NOT_READY, tiny2040_ads1015_driver.read(&sample));
    TEST_ASSERT_EQUAL_UINT(2u, conversion_reads);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_failed_initialization_disables_irq_and_allows_retry);
    RUN_TEST(test_only_ready_falling_edges_trigger_a_read);
    RUN_TEST(test_signed_samples_are_reported_in_microvolts);
    RUN_TEST(test_transfer_errors_preserve_the_output);
    RUN_TEST(test_data_ready_during_transfer_is_preserved_for_the_next_read);
    return UNITY_END();
}
