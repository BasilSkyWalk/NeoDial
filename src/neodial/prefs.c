#include "neodial/prefs.h"

#include "core/hash.h"
#include "engine/card_files.h"
#include "hal/storage.h"
#include "neodial/song_favorites.h"

enum {
    MAGIC = 0x49534F46,
    CHECKED_BYTES = PREFS_BYTES - 4
};

const char PREFS_PATH[] = "/.echo/neodial.bin";

const CardFile INTERFACE_CARD_FILES[] = {
    {PREFS_PATH, CARD_FILE_SMALL_BYTES},
    {SONG_FAVORITES_PATH, CARD_FILE_SMALL_BYTES},
};
const uint32_t INTERFACE_CARD_FILE_COUNT =
    sizeof INTERFACE_CARD_FILES / sizeof INTERFACE_CARD_FILES[0];

static void put_le32(uint8_t *bytes, uint32_t value)
{
    for (int index = 0; index < 4; index++) {
        bytes[index] = (uint8_t)(value >> (8 * index));
    }
}

static uint32_t le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

Prefs prefs_defaults(void)
{
    return (Prefs){.palette = PALETTE_AUTO,

                   .reduce_motion = false,
                   .station_id = PREFS_NO_STATION,
                   .needle = 0};
}

void prefs_encode(const Prefs *prefs, uint8_t *bytes)
{
    for (int index = 0; index < PREFS_BYTES; index++) {
        bytes[index] = 0;
    }
    put_le32(bytes, MAGIC);
    bytes[4] = PREFS_VERSION;
    bytes[5] = (uint8_t)prefs->palette;

    bytes[7] = prefs->reduce_motion;
    put_le32(bytes + 8, prefs->station_id);
    put_le32(bytes + 12, (uint32_t)prefs->needle);
    bytes[16] = prefs->hide_battery_percent;
    bytes[17] = prefs->twelve_hour;
    put_le32(bytes + CHECKED_BYTES, hash_update(HASH_START, bytes, CHECKED_BYTES));
}

bool prefs_decode(const uint8_t *bytes, uint32_t length, Prefs *prefs)
{
    if (length < PREFS_BYTES || le32(bytes) != MAGIC || bytes[4] != PREFS_VERSION ||
        bytes[5] >= PALETTE_COUNT ||
        le32(bytes + CHECKED_BYTES) != hash_update(HASH_START, bytes, CHECKED_BYTES)) {
        return false;
    }
    *prefs = (Prefs){.palette = (PaletteKind)bytes[5],

                     .reduce_motion = bytes[7] != 0,
                     .hide_battery_percent = bytes[16] != 0,
                     .twelve_hour = bytes[17] != 0,
                     .station_id = le32(bytes + 8),
                     .needle = (int32_t)le32(bytes + 12)};
    return true;
}

Prefs prefs_load(void)
{
    Prefs prefs = prefs_defaults();
    HalFile file;
    uint8_t bytes[PREFS_BYTES];
    if (hal_file_open(&file, PREFS_PATH)) {
        if (!hal_file_read(file, 0, bytes, sizeof bytes) ||
            !prefs_decode(bytes, sizeof bytes, &prefs)) {
            prefs = prefs_defaults();
        }
        hal_file_close(&file);
    }
    return prefs;
}

bool prefs_save(const Prefs *prefs)
{
    uint8_t bytes[PREFS_BYTES];
    prefs_encode(prefs, bytes);
    return hal_file_write_at(PREFS_PATH, 0, bytes, sizeof bytes);
}
