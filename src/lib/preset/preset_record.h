#ifndef LIB_PRESET_PRESET_RECORD_H
#define LIB_PRESET_PRESET_RECORD_H

#include "preset.h"

enum {
    PRESET_RECORD_SIZE = 378,
};

/* Encode one version 1 record. An invalid setting leaves record unchanged. */
bool preset_record_encode(uint8_t record[PRESET_RECORD_SIZE], const pedal_settings_t *settings,
                          uint32_t generation);

/* Decode into scratch storage. If validation fails, settings may have changed.
 * Generation is assigned only on success. */
bool preset_record_decode(const uint8_t record[PRESET_RECORD_SIZE], pedal_settings_t *settings,
                          uint32_t *generation);

#endif
