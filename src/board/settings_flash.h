#ifndef USB_MIDI_PEDAL_BOARD_SETTINGS_FLASH_H
#define USB_MIDI_PEDAL_BOARD_SETTINGS_FLASH_H

#include "drivers/flash_storage/flash_storage.h"

/* Bind a descriptor to the board's linker-reserved settings region. */
bool board_settings_flash_init(flash_storage_t *flash);

#endif
