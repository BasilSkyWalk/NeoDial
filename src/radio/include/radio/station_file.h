#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hal/storage.h"
#include "library/library.h"
#include "radio/schedule.h"
#include "radio/stations.h"

enum {
    STATION_FILE_VERSION = 2,
    STATION_FILE_HEADER_BYTES = 16,
    STATION_FILE_RECORD_BYTES = 56,
    STATION_LINEUP_VERSION = 1,
    STATION_LINEUP_BYTES = 12 + STATIONS_MOST * 40 + 4
};

extern const char STATION_FILE_PATH[];
extern const char STATION_LINEUP_PATH[];

typedef void (*StationFileProgress)(uint32_t done, uint32_t total);

typedef struct StationMembers {
    HalFile file;
    const Library *library;
    uint32_t first;
    uint32_t count;
    bool open;
} StationMembers;

bool station_file_build(const Library *library, Stations *stations, StationTotals *totals,
                        const StationFactsSource *facts, StationFileProgress progress);
bool station_file_load(const Library *library, Stations *stations);
bool station_file_save(const Library *library, const Stations *stations);
bool station_file_add(const Library *library, Stations *stations, Station station,
                      StationFileProgress progress);
void station_lineup_encode(const Stations *stations, uint8_t *bytes);
bool station_lineup_decode(const uint8_t *bytes, Stations *stations);
bool station_members_open(StationMembers *members, const Library *library, int station);
void station_members_close(StationMembers *members);
bool station_members_track(const StationMembers *members, uint32_t member, uint16_t *track);
ScheduleSource station_members_source(StationMembers *members);
