#include "ads1015.h"

#include <stdbool.h>
#include <stddef.h>

#include "board/board_config.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/sync.h"
#include "pico/error.h"

#define ADS1015_REGISTER_CONVERSION 0x00u
#define ADS1015_REGISTER_CONFIG 0x01u
#define ADS1015_REGISTER_LOW_THRESHOLD 0x02u
#define ADS1015_REGISTER_HIGH_THRESHOLD 0x03u

#define ADS1015_CONFIG_CONTINUOUS_AIN0_4V096_1600SPS 0x4280u
#define ADS1015_CONFIG_OS_START_CONVERSION 0x8000u
#define ADS1015_SAMPLE_SIGN_BIT 0x0800u
#define ADS1015_SAMPLE_UV_PER_LSB 2000u

static volatile bool data_ready;
static bool initialized;

static error_code_t transfer_result(int bytes_transferred, size_t expected_bytes)
{
    if (bytes_transferred == PICO_ERROR_TIMEOUT) {
        return ERROR_CODE_TIMEOUT;
    }

    return bytes_transferred == (int)expected_bytes ? ERROR_CODE_OK : ERROR_CODE_IO;
}

static error_code_t write_register(uint8_t reg, uint16_t value)
{
    const uint8_t bytes[] = {
        reg,
        (uint8_t)(value >> 8),
        (uint8_t)value,
    };

    const int written = i2c_write_timeout_us(
        BOARD_INPUT_I2C_INSTANCE, BOARD_EXPRESSION_ADC_I2C_ADDRESS,
        bytes, sizeof(bytes), false, BOARD_INPUT_I2C_TIMEOUT_US);
    return transfer_result(written, sizeof(bytes));
}

static void data_ready_gpio_callback(uint gpio, uint32_t events)
{
    if ((gpio == BOARD_EXPRESSION_ADC_READY_PIN) &&
        ((events & GPIO_IRQ_EDGE_FALL) != 0u)) {
        data_ready = true;
    }
}

static error_code_t ads1015_init(void)
{
    initialized = false;

    gpio_set_irq_enabled(BOARD_EXPRESSION_ADC_READY_PIN,
                         GPIO_IRQ_EDGE_FALL,
                         false);
    data_ready = false;
    gpio_init(BOARD_EXPRESSION_ADC_READY_PIN);
    gpio_set_dir(BOARD_EXPRESSION_ADC_READY_PIN, GPIO_IN);
    gpio_pull_up(BOARD_EXPRESSION_ADC_READY_PIN);

    /* Threshold MSBs enable conversion-ready mode on ALERT/RDY. */
    error_code_t result = write_register(ADS1015_REGISTER_LOW_THRESHOLD, 0x0000u);
    if (result != ERROR_CODE_OK) {
        return result;
    }
    result = write_register(ADS1015_REGISTER_HIGH_THRESHOLD, 0x8000u);
    if (result != ERROR_CODE_OK) {
        return result;
    }
    result = write_register(ADS1015_REGISTER_CONFIG,
                            ADS1015_CONFIG_CONTINUOUS_AIN0_4V096_1600SPS |
                                ADS1015_CONFIG_OS_START_CONVERSION);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    gpio_set_irq_enabled_with_callback(BOARD_EXPRESSION_ADC_READY_PIN,
                                       GPIO_IRQ_EDGE_FALL,
                                       true,
                                       data_ready_gpio_callback);
    initialized = true;
    return ERROR_CODE_OK;
}

static bool take_ready(void)
{
    const uint32_t interrupt_state = save_and_disable_interrupts();
    const bool ready = data_ready;
    data_ready = false;
    restore_interrupts(interrupt_state);

    return ready;
}

static error_code_t ads1015_read(uint32_t *sample_uv)
{
    if (sample_uv == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (!initialized || !take_ready()) {
        return ERROR_CODE_NOT_READY;
    }

    const uint8_t reg = ADS1015_REGISTER_CONVERSION;
    const int written = i2c_write_timeout_us(
        BOARD_INPUT_I2C_INSTANCE, BOARD_EXPRESSION_ADC_I2C_ADDRESS,
        &reg, sizeof(reg), true, BOARD_INPUT_I2C_TIMEOUT_US);
    error_code_t result = transfer_result(written, sizeof(reg));
    if (result != ERROR_CODE_OK) {
        return result;
    }

    uint8_t bytes[2];
    const int received = i2c_read_timeout_us(
        BOARD_INPUT_I2C_INSTANCE, BOARD_EXPRESSION_ADC_I2C_ADDRESS,
        bytes, sizeof(bytes), false, BOARD_INPUT_I2C_TIMEOUT_US);
    result = transfer_result(received, sizeof(bytes));
    if (result != ERROR_CODE_OK) {
        return result;
    }

    /* A conversion completed during the transfer. Leave it pending. */
    if (data_ready) {
        return ERROR_CODE_NOT_READY;
    }

    const uint32_t raw = (((uint32_t)bytes[0] << 8) | bytes[1]) >> 4;
    *sample_uv = (raw & ADS1015_SAMPLE_SIGN_BIT) != 0u ? 0u : raw * ADS1015_SAMPLE_UV_PER_LSB;
    return ERROR_CODE_OK;
}

const expression_driver_t tiny2040_ads1015_driver = {
    .init = ads1015_init,
    .read = ads1015_read,
};
