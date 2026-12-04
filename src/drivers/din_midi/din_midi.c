#include "din_midi.h"

#include <stddef.h>

#include "board/board_config.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"

enum {
    DIN_MIDI_BAUD_RATE = 31250U,
    DIN_MIDI_DATA_BITS = 8U,
    DIN_MIDI_STOP_BITS = 1U,
    MIDI_CHANNEL_COUNT = 16U,
    MIDI_DATA_MAX = 127U,
    MIDI_STATUS_PROGRAM_CHANGE = 0xC0U,
    MIDI_STATUS_CONTROL_CHANGE = 0xB0U,
};

static bool din_midi_initialized;

bool din_midi_init(void)
{
    const uint actual_baud_rate = uart_init(BOARD_DIN_MIDI_UART_INSTANCE, DIN_MIDI_BAUD_RATE);
    if (actual_baud_rate == 0U) {
        din_midi_initialized = false;
        return false;
    }

    uart_set_format(BOARD_DIN_MIDI_UART_INSTANCE,
                    DIN_MIDI_DATA_BITS,
                    DIN_MIDI_STOP_BITS,
                    UART_PARITY_NONE);
    gpio_set_function(BOARD_DIN_MIDI_UART_TX_PIN, GPIO_FUNC_UART);
    din_midi_initialized = true;
    return true;
}

static bool din_midi_write(const uint8_t *bytes, size_t length)
{
    if (!din_midi_initialized) {
        return false;
    }

    uart_write_blocking(BOARD_DIN_MIDI_UART_INSTANCE, bytes, length);
    uart_tx_wait_blocking(BOARD_DIN_MIDI_UART_INSTANCE);
    return true;
}

bool din_midi_send_program_change(uint8_t channel, uint8_t program)
{
    if (channel >= MIDI_CHANNEL_COUNT || program > MIDI_DATA_MAX) {
        return false;
    }

    const uint8_t message[] = {
        (uint8_t)(MIDI_STATUS_PROGRAM_CHANGE | channel),
        program,
    };
    return din_midi_write(message, sizeof(message));
}

bool din_midi_send_control_change(uint8_t channel, uint8_t controller, uint8_t value)
{
    if (channel >= MIDI_CHANNEL_COUNT || controller > MIDI_DATA_MAX || value > MIDI_DATA_MAX) {
        return false;
    }

    const uint8_t message[] = {
        (uint8_t)(MIDI_STATUS_CONTROL_CHANGE | channel),
        controller,
        value,
    };
    return din_midi_write(message, sizeof(message));
}
