#include "settings_flash.h"

/* Absolute linker symbols. Their addresses are the values of the reservation. */
extern const uint8_t __settings_flash_offset;
extern const uint8_t __settings_flash_capacity;

bool board_settings_flash_init(flash_storage_t *flash)
{
    const flash_storage_region_t region = {
        .flash_offset = (uint32_t)(uintptr_t)&__settings_flash_offset,
        .capacity = (size_t)(uintptr_t)&__settings_flash_capacity,
    };
    return flash_storage_init(flash, &region);
}
