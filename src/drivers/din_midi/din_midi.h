#ifndef DRIVERS_DIN_MIDI_DIN_MIDI_H
#define DRIVERS_DIN_MIDI_DIN_MIDI_H

#include <stdbool.h>
#include <stdint.h>

bool din_midi_init(void);
bool din_midi_send_program_change(uint8_t channel, uint8_t program);
bool din_midi_send_control_change(uint8_t channel, uint8_t controller, uint8_t value);

#endif /* DRIVERS_DIN_MIDI_DIN_MIDI_H */
