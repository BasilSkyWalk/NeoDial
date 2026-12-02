#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hal/storage.h"
#include "library/library.h"
#include "radio/schedule.h"
#include "radio/stations.h"

enum {
    STATION_FILE_VERSION = 1,
    STATION_FILE_HEADER_BYTES = 16,
    STATION_FILE_RECORD_BYTES = 56
};

extern const char STATION_FILE_PATH[];

typedef void (*StationFileProgress)(uint32_t done, uint32_t total);

typedef struct StationMembers {
    HalFile file;
    const Library *library;
    uint32_t first;
    uint32_t count;
    bool open;
} StationMembers;

bool station_file_build(const Library *library, Stations *stations, StationTotals *totals,
                        StationFileProgress progress);
bool station_file_load(const Library *library, Stations *stations);
bool station_file_set_hidden(const Library *library, int station, bool hidden);
bool station_members_open(StationMembers *members, const Library *library, int station);
void station_members_close(StationMembers *members);
bool station_members_track(const StationMembers *members, uint32_t member, uint16_t *track);
ScheduleSource station_members_source(StationMembers *members);
