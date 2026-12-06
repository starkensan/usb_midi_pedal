#include "mcp23017_footswitch.h"

#include <stddef.h>

#include "board/board_config.h"
#include "pico/error.h"

#define MCP23017_REG_IODIRA 0x00u
#define MCP23017_REG_IPOLA  0x02u
#define MCP23017_REG_GPPUA  0x0cu
#define MCP23017_REG_GPIOA  0x12u

enum { FOOTSWITCH_COUNT = 6 };
#define FOOTSWITCH_INPUT_MASK ((1u << FOOTSWITCH_COUNT) - 1u)

static bool initialized;

static error_code_t transfer_result(int transferred, size_t expected)
{
    if (transferred == (int)expected) {
        return ERROR_CODE_OK;
    }
    return transferred == PICO_ERROR_TIMEOUT ? ERROR_CODE_TIMEOUT : ERROR_CODE_IO;
}

static error_code_t write_register(uint8_t reg, uint8_t value)
{
    const uint8_t data[] = {reg, value};
    const int transferred = i2c_write_timeout_us(
        BOARD_INPUT_I2C_INSTANCE, BOARD_FOOTSWITCH_EXPANDER_I2C_ADDRESS,
        data, sizeof(data), false, BOARD_INPUT_I2C_TIMEOUT_US);
    return transfer_result(transferred, sizeof(data));
}

static error_code_t footswitch_init(void)
{
    initialized = false;

    /* Inputs are externally pulled up; keep all Port A pins high impedance. */
    error_code_t result = write_register(MCP23017_REG_IODIRA, 0xffu);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    result = write_register(MCP23017_REG_IPOLA, 0x00u);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    result = write_register(MCP23017_REG_GPPUA, 0x00u);
    initialized = result == ERROR_CODE_OK;
    return result;
}

static error_code_t footswitch_read(uint32_t *pressed_mask)
{
    if (pressed_mask == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (!initialized) {
        return ERROR_CODE_NOT_READY;
    }

    const uint8_t reg = MCP23017_REG_GPIOA;
    const int written = i2c_write_timeout_us(
        BOARD_INPUT_I2C_INSTANCE, BOARD_FOOTSWITCH_EXPANDER_I2C_ADDRESS,
        &reg, sizeof(reg), true, BOARD_INPUT_I2C_TIMEOUT_US);
    const error_code_t write_result = transfer_result(written, sizeof(reg));
    if (write_result != ERROR_CODE_OK) {
        return write_result;
    }

    uint8_t gpio_state;
    const int received = i2c_read_timeout_us(
        BOARD_INPUT_I2C_INSTANCE, BOARD_FOOTSWITCH_EXPANDER_I2C_ADDRESS,
        &gpio_state, sizeof(gpio_state), false, BOARD_INPUT_I2C_TIMEOUT_US);
    const error_code_t read_result = transfer_result(received, sizeof(gpio_state));
    if (read_result == ERROR_CODE_OK) {
        *pressed_mask = ~(uint32_t)gpio_state & FOOTSWITCH_INPUT_MASK;
    }
    return read_result;
}

const footswitch_driver_t mcp23017_footswitch_driver = {
    .init = footswitch_init,
    .switch_count = FOOTSWITCH_COUNT,
    .read = footswitch_read,
};
