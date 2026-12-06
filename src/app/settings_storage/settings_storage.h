#ifndef APP_SETTINGS_STORAGE_SETTINGS_STORAGE_H
#define APP_SETTINGS_STORAGE_SETTINGS_STORAGE_H

#include "drivers/flash_storage/flash_storage.h"
#include "error_code.h"
#include "lib/preset/preset.h"

enum {
    SETTINGS_STORAGE_CAPACITY = 2U * FLASH_STORAGE_SECTOR_SIZE,
};

/* Caller-owned SRAM workspace. Call serially outside interrupt context.
 * Do not pass the workspace's internal fields as input or output. */
typedef struct {
    const flash_storage_t *flash;
    pedal_settings_t decoded;
    uint8_t record[2U * FLASH_STORAGE_PAGE_SIZE];
    uint8_t readback[2U * FLASH_STORAGE_PAGE_SIZE];
} settings_storage_t;

/* Borrow a driver bound to a reserved region of at least SETTINGS_STORAGE_CAPACITY bytes.
 * The driver must stay initialized and bound to the same region while in use. */
error_code_t settings_storage_init(settings_storage_t *storage, const flash_storage_t *flash);

/* Leave settings unchanged unless an eligible record is recovered.
 * Return NOT_READY for an empty or invalid store, and STORAGE if no record
 * can be recovered and a flash read failed. */
error_code_t settings_storage_load(settings_storage_t *storage, pedal_settings_t *settings);

/* Compatible with settings_save_fn. Context points to a settings_storage_t. */
error_code_t settings_storage_save(void *context, const pedal_settings_t *settings);

#endif
