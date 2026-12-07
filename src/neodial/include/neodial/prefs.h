#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "neodial/palette.h"

enum {
    PREFS_VERSION = 1,
    PREFS_BYTES = 32
};

#define PREFS_NO_STATION UINT32_C(0xFFFFFFFF)

extern const char PREFS_PATH[];

typedef struct Prefs {
    PaletteKind palette;

    bool reduce_motion;
    bool hide_battery_percent;
    bool twelve_hour;
    uint32_t station_id;
    int32_t needle;
} Prefs;

Prefs prefs_defaults(void);
void prefs_encode(const Prefs *prefs, uint8_t *bytes);
bool prefs_decode(const uint8_t *bytes, uint32_t length, Prefs *prefs);
Prefs prefs_load(void);
bool prefs_save(const Prefs *prefs);
