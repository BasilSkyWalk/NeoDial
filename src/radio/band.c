#include "radio/band.h"

int32_t band_station_position(int station)
{
    return station * BAND_CLICKS_PER_STATION * BAND_ONE;
}

int32_t band_lowest(void)
{
    return -BAND_OVERHANG * BAND_ONE;
}

int32_t band_highest(int stations)
{
    int last = stations > 0 ? stations - 1 : 0;
    return band_station_position(last) + BAND_OVERHANG * BAND_ONE;
}

int32_t band_clamp(int32_t position, int stations)
{
    if (position < band_lowest()) {
        return band_lowest();
    }
    return position > band_highest(stations) ? band_highest(stations) : position;
}

BandNearest band_nearest(int32_t position, int stations)
{
    int32_t pitch = BAND_CLICKS_PER_STATION * BAND_ONE;
    int32_t shifted = position + pitch / 2;
    int station = shifted < 0 ? 0 : (int)(shifted / pitch);
    if (station >= stations) {
        station = stations > 0 ? stations - 1 : 0;
    }
    int32_t distance = position - band_station_position(station);
    return (BandNearest){station, distance < 0 ? -distance : distance};
}

uint32_t band_clarity(int32_t distance)
{
    int32_t beyond = distance - BAND_CLEAR_AT;
    if (beyond <= 0) {
        return BAND_ONE;
    }
    int32_t clarity = BAND_ONE - beyond * BAND_ONE / BAND_FADE_OVER;
    return clarity < 0 ? 0 : (uint32_t)clarity;
}

uint32_t band_static_gain(uint32_t clarity)
{
    return (BAND_ONE - clarity) * BAND_STATIC_MOST / BAND_ONE;
}

uint32_t band_station_gain(uint32_t clarity)
{
    uint64_t cubed = (uint64_t)clarity * clarity * clarity;
    uint32_t power = 0;
    while ((uint64_t)(power + 1) * (power + 1) * BAND_ONE <= cubed) {
        power++;
    }
    return power * BAND_STATION_MOST / BAND_ONE;
}
