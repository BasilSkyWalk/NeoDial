#pragma once

#include <stdint.h>

enum {
    BAND_CLICKS_PER_STATION = 9,
    BAND_OVERHANG = 4,
    BAND_ONE = 1000,
    BAND_CLEAR_AT = 120,
    BAND_FADE_OVER = 2200,
    BAND_STATIC_MOST = 300,
    BAND_STATION_MOST = 900
};

typedef struct BandNearest {
    int station;
    int32_t distance;
} BandNearest;

int32_t band_station_position(int station);
int32_t band_lowest(void);
int32_t band_highest(int stations);
int32_t band_clamp(int32_t position, int stations);
BandNearest band_nearest(int32_t position, int stations);
uint32_t band_clarity(int32_t distance);
uint32_t band_static_gain(uint32_t clarity);
uint32_t band_station_gain(uint32_t clarity);
