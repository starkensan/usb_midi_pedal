#include "settings_storage.h"

#include <string.h>

#include "lib/preset/preset_record.h"

enum {
    SLOT_COUNT = 2,
    MARKER_OFFSET = 2U * FLASH_STORAGE_PAGE_SIZE,
};

_Static_assert((unsigned)PRESET_RECORD_SIZE <= MARKER_OFFSET, "Record must fit before the marker");
_Static_assert(MARKER_OFFSET + FLASH_STORAGE_PAGE_SIZE <= FLASH_STORAGE_SECTOR_SIZE,
               "Marker page must fit in one slot");

static const uint8_t marker[] = {'D', 'O', 'N', 'E'};

typedef struct {
    int newest_slot;
    uint32_t generation;
    bool read_error;
} slot_scan_t;

static bool generation_is_newer(uint32_t candidate, uint32_t reference)
{
    const uint32_t difference = candidate - reference;
    return difference != 0U && difference < UINT32_C(0x80000000);
}

static slot_scan_t scan_slots(settings_storage_t *storage, pedal_settings_t *settings)
{
    slot_scan_t scan = {.newest_slot = -1};
    for (int slot = 0; slot < SLOT_COUNT; ++slot) {
        const size_t offset = (size_t)slot * FLASH_STORAGE_SECTOR_SIZE;
        uint8_t stored_marker[sizeof(marker)];
        if (!flash_storage_read(storage->flash, offset + MARKER_OFFSET, stored_marker,
                                sizeof(stored_marker))) {
            scan.read_error = true;
            continue;
        }
        if (memcmp(stored_marker, marker, sizeof(marker)) != 0) {
            continue;
        }
        if (!flash_storage_read(storage->flash, offset, storage->readback, PRESET_RECORD_SIZE)) {
            scan.read_error = true;
            continue;
        }

        uint32_t generation;
        if (!preset_record_decode(storage->readback, &storage->decoded, &generation)) {
            continue;
        }
        if (scan.newest_slot < 0 || generation_is_newer(generation, scan.generation)) {
            scan.newest_slot = slot;
            scan.generation = generation;
            if (settings != NULL) {
                *settings = storage->decoded;
            }
        }
    }
    return scan;
}

error_code_t settings_storage_init(settings_storage_t *storage, const flash_storage_t *flash)
{
    if (storage == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    storage->flash = NULL;
    if (flash == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (flash_storage_capacity(flash) < SETTINGS_STORAGE_CAPACITY) {
        return ERROR_CODE_OUT_OF_RANGE;
    }

    storage->flash = flash;
    return ERROR_CODE_OK;
}

error_code_t settings_storage_load(settings_storage_t *storage, pedal_settings_t *settings)
{
    if (storage == NULL || settings == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (storage->flash == NULL) {
        return ERROR_CODE_NOT_READY;
    }

    const slot_scan_t scan = scan_slots(storage, settings);
    if (scan.newest_slot >= 0) {
        return ERROR_CODE_OK;
    }
    return scan.read_error ? ERROR_CODE_STORAGE : ERROR_CODE_NOT_READY;
}

static bool record_matches_flash(settings_storage_t *storage, size_t offset)
{
    return flash_storage_read(storage->flash, offset, storage->readback, sizeof(storage->readback)) &&
           memcmp(storage->record, storage->readback, sizeof(storage->record)) == 0;
}

static bool commit_slot(settings_storage_t *storage, size_t offset)
{
    memset(storage->readback, 0xff, FLASH_STORAGE_PAGE_SIZE);
    memcpy(storage->readback, marker, sizeof(marker));

    /* A reported write failure may follow a completed flash operation.
     * Verify the marker and the complete record before reporting success. */
    (void)flash_storage_write(storage->flash, offset + MARKER_OFFSET, storage->readback,
                             FLASH_STORAGE_PAGE_SIZE);
    return flash_storage_read(storage->flash, offset + MARKER_OFFSET, storage->readback,
                              sizeof(marker)) &&
           memcmp(storage->readback, marker, sizeof(marker)) == 0 &&
           record_matches_flash(storage, offset);
}

error_code_t settings_storage_save(void *context, const pedal_settings_t *settings)
{
    settings_storage_t *storage = context;
    if (storage == NULL || settings == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (storage->flash == NULL) {
        return ERROR_CODE_NOT_READY;
    }

    const slot_scan_t scan = scan_slots(storage, NULL);
    if (scan.read_error) {
        return ERROR_CODE_STORAGE;
    }
    const uint32_t generation = scan.newest_slot < 0 ? 1U : scan.generation + 1U;
    memset(storage->record, 0xff, sizeof(storage->record));
    if (!preset_record_encode(storage->record, settings, generation)) {
        return ERROR_CODE_OUT_OF_RANGE;
    }

    const size_t offset = scan.newest_slot == 0 ? FLASH_STORAGE_SECTOR_SIZE : 0U;
    if (!flash_storage_erase(storage->flash, offset, FLASH_STORAGE_SECTOR_SIZE) ||
        !flash_storage_write(storage->flash, offset, storage->record, sizeof(storage->record)) ||
        !record_matches_flash(storage, offset) || !commit_slot(storage, offset)) {
        return ERROR_CODE_STORAGE;
    }
    return ERROR_CODE_OK;
}
