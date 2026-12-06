#include "mcp3421.h"

#include <stddef.h>

#include "board/pi_pedal_input_config.h"
#include "hardware/gpio.h"
#include "pico/error.h"
#include "pico/stdlib.h"

enum {
    MCP3421_CONFIG_CONTINUOUS_14BIT_GAIN_1 = 0x14,
    MCP3421_CONFIG_SETTINGS_MASK = 0x1f,
    MCP3421_CONFIG_NOT_READY = 0x80,
    MCP3421_SAMPLE_SIGN_BIT = 0x2000,
    MCP3421_SAMPLE_MASK = 0x3fff,
    MCP3421_SAMPLE_UV_PER_LSB = 250,
    MCP3421_TRANSFER_TIMEOUT_US = 5000,
};

static bool initialized;

static error_code_t transfer_result(int bytes_transferred, size_t expected_bytes)
{
    if (bytes_transferred == PICO_ERROR_TIMEOUT) {
        return ERROR_CODE_TIMEOUT;
    }

    return bytes_transferred == (int)expected_bytes ? ERROR_CODE_OK : ERROR_CODE_IO;
}

static error_code_t mcp3421_init(void)
{
    const uint8_t config = MCP3421_CONFIG_CONTINUOUS_14BIT_GAIN_1;
    initialized = false;

    i2c_init(PI_PEDAL_EXPRESSION_I2C_INSTANCE, PI_PEDAL_EXPRESSION_I2C_BAUD_RATE_HZ);
    gpio_set_function(PI_PEDAL_EXPRESSION_I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(PI_PEDAL_EXPRESSION_I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(PI_PEDAL_EXPRESSION_I2C_SDA_PIN);
    gpio_pull_up(PI_PEDAL_EXPRESSION_I2C_SCL_PIN);

    const int written = i2c_write_blocking_until(
        PI_PEDAL_EXPRESSION_I2C_INSTANCE, PI_PEDAL_EXPRESSION_I2C_ADDRESS,
        &config, sizeof(config), false, make_timeout_time_us(MCP3421_TRANSFER_TIMEOUT_US));

    const error_code_t result = transfer_result(written, sizeof(config));
    initialized = result == ERROR_CODE_OK;
    return result;
}

static error_code_t mcp3421_read(uint32_t *sample_uv)
{
    if (sample_uv == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (!initialized) {
        return ERROR_CODE_NOT_READY;
    }

    uint8_t response[3];
    const int received = i2c_read_blocking_until(
        PI_PEDAL_EXPRESSION_I2C_INSTANCE, PI_PEDAL_EXPRESSION_I2C_ADDRESS,
        response, sizeof(response), false, make_timeout_time_us(MCP3421_TRANSFER_TIMEOUT_US));

    const error_code_t result = transfer_result(received, sizeof(response));
    if (result != ERROR_CODE_OK) {
        return result;
    }

    const uint8_t config = response[2];
    if ((config & MCP3421_CONFIG_SETTINGS_MASK) != MCP3421_CONFIG_CONTINUOUS_14BIT_GAIN_1) {
        return ERROR_CODE_IO;
    }
    if ((config & MCP3421_CONFIG_NOT_READY) != 0u) {
        return ERROR_CODE_NOT_READY;
    }

    const uint32_t raw = (((uint32_t)response[0] << 8) | response[1]) & MCP3421_SAMPLE_MASK;
    *sample_uv = (raw & MCP3421_SAMPLE_SIGN_BIT) != 0u ? 0u : raw * MCP3421_SAMPLE_UV_PER_LSB;
    return ERROR_CODE_OK;
}

const expression_driver_t pi_pedal_mcp3421_driver = {
    .init = mcp3421_init,
    .read = mcp3421_read,
};
