#include <string.h>

#include "unity.h"
#include "drivers/display/ssd1306.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

static unsigned int writes;
static unsigned int fail_write;
static uint8_t last_packet[129];
static size_t last_length;
static uint8_t page_data[8][128];
static uint8_t packets[64][3];
static size_t packet_lengths[64];
i2c_inst_t *i2c0;

unsigned int i2c_init(i2c_inst_t *i2c, unsigned int baudrate)
{
    (void)i2c;
    return baudrate;
}

int i2c_write_blocking_until(i2c_inst_t *i2c, uint8_t address, const uint8_t *data,
                             size_t length, bool nostop, absolute_time_t until)
{
    (void)i2c;
    (void)nostop;
    TEST_ASSERT_EQUAL_UINT32(10000u, until);
    TEST_ASSERT_EQUAL_HEX8(0x3c, address);
    ++writes;
    if (writes == fail_write)
    {
        return -1;
    }
    TEST_ASSERT_LESS_OR_EQUAL(sizeof(last_packet), length);
    memcpy(last_packet, data, length);
    last_length = length;
    if (writes <= 64u)
    {
        packet_lengths[writes - 1u] = length;
        memcpy(packets[writes - 1u], data, length < 3u ? length : 3u);
    }
    if ((length == 129u) && (writes >= 4u))
    {
        unsigned int page = ((writes - 4u) / 4u) % 8u;
        memcpy(page_data[page], data + 1u, 128u);
    }
    return (int)length;
}

absolute_time_t make_timeout_time_us(uint64_t us) { return us; }
void sleep_ms(uint32_t ms) { (void)ms; }
void gpio_set_function(uint gpio, uint function) { (void)gpio; (void)function; }
void gpio_pull_up(uint gpio) { (void)gpio; }

void setUp(void)
{
    writes = 0u;
    fail_write = 0u;
    last_length = 0u;
    memset(page_data, 0, sizeof(page_data));
    memset(packets, 0, sizeof(packets));
    memset(packet_lengths, 0, sizeof(packet_lengths));
}

void tearDown(void) {}

void test_common_interface_flush_and_settings(void)
{
    const display_driver_t *driver = &ssd1306_driver;
    uint8_t framebuffer[1024];
    size_t page;

    TEST_ASSERT_TRUE(driver->init());
    TEST_ASSERT_EQUAL_UINT(3u, packet_lengths[5]);
    TEST_ASSERT_EQUAL_HEX8(0x8du, packets[5][1]);
    TEST_ASSERT_EQUAL_HEX8(0x14u, packets[5][2]);
    TEST_ASSERT_EQUAL_HEX8(0x20u, packets[6][1]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, packets[6][2]);
    writes = 0u;
    for (page = 0; page < 8u; ++page)
    {
        memset(framebuffer + page * 128u, (int)(page + 1u), 128u);
    }
    TEST_ASSERT_FALSE(driver->flush(NULL, sizeof(framebuffer)));
    TEST_ASSERT_FALSE(driver->flush(framebuffer, sizeof(framebuffer) - 1u));
    TEST_ASSERT_EQUAL_UINT(0u, writes);
    TEST_ASSERT_TRUE(driver->flush(framebuffer, sizeof(framebuffer)));
    TEST_ASSERT_EQUAL_UINT(32u, writes);
    for (page = 0; page < 8u; ++page)
    {
        TEST_ASSERT_EQUAL_HEX8(0xb0u + page, packets[page * 4u][1]);
        TEST_ASSERT_EQUAL_HEX8(0x00u, packets[page * 4u + 1u][1]);
        TEST_ASSERT_EQUAL_HEX8(0x10u, packets[page * 4u + 2u][1]);
        TEST_ASSERT_EQUAL_MEMORY(framebuffer + page * 128u, page_data[page], 128u);
    }

    TEST_ASSERT_TRUE(driver->set_contrast(0x42u));
    TEST_ASSERT_EQUAL_UINT(3u, last_length);
    TEST_ASSERT_EQUAL_HEX8(0x81u, last_packet[1]);
    TEST_ASSERT_EQUAL_HEX8(0x42u, last_packet[2]);
    TEST_ASSERT_TRUE(driver->set_power(false));
    TEST_ASSERT_EQUAL_HEX8(0xaeu, last_packet[1]);
    TEST_ASSERT_TRUE(driver->set_invert(true));
    TEST_ASSERT_EQUAL_HEX8(0xa7u, last_packet[1]);

    fail_write = writes + 2u;
    TEST_ASSERT_FALSE(driver->flush(framebuffer, sizeof(framebuffer)));
    fail_write = writes + 1u;
    TEST_ASSERT_FALSE(driver->set_power(true));
    fail_write = writes + 1u;
    TEST_ASSERT_FALSE(driver->set_contrast(0x55u));
    fail_write = writes + 1u;
    TEST_ASSERT_FALSE(driver->set_invert(false));
}

void test_failed_initialization_leaves_driver_uninitialized(void)
{
    uint8_t framebuffer[1024] = {0};
    const display_driver_t *driver = &ssd1306_driver;

    fail_write = 1u;
    TEST_ASSERT_FALSE(driver->init());
    TEST_ASSERT_FALSE(driver->flush(framebuffer, sizeof(framebuffer)));
    TEST_ASSERT_FALSE(driver->set_power(true));
    TEST_ASSERT_FALSE(driver->set_contrast(0x55u));
    TEST_ASSERT_FALSE(driver->set_invert(true));
    TEST_ASSERT_EQUAL_UINT(1u, writes);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_common_interface_flush_and_settings);
    RUN_TEST(test_failed_initialization_leaves_driver_uninitialized);
    return UNITY_END();
}
