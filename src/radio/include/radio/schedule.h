#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/permutation.h"

enum {
    SCHEDULE_DAY_MS = 86400000,
    SCHEDULE_SHORTEST_MS = 1000
};

typedef struct ScheduleSong {
    uint16_t track;
    uint16_t artist;
    uint32_t duration_ms;
} ScheduleSong;

typedef struct ScheduleSource {
    uint32_t count;
    bool (*song_at)(void *context, uint32_t member, ScheduleSong *song);
    void *context;
} ScheduleSource;

typedef struct ScheduleWalk {
    uint32_t station;
    uint32_t day;
    uint32_t cycle;
    Permutation order;
    uint32_t next_member;
    bool held;
    uint32_t held_member;
    bool started;
    uint16_t last_artist;
    uint32_t start_ms;
    ScheduleSong song;
} ScheduleWalk;

typedef struct SchedulePlace {
    ScheduleSong song;
    uint32_t start_ms;
    uint32_t offset_ms;
} SchedulePlace;

uint32_t schedule_seed(uint32_t station, uint32_t day, uint32_t cycle);
void schedule_begin(ScheduleWalk *walk, ScheduleSource source, uint32_t station, uint32_t day);
bool schedule_step(ScheduleWalk *walk, ScheduleSource source);
bool schedule_at(ScheduleWalk *walk, ScheduleSource source, uint32_t station, uint32_t day,
                 uint32_t ms_since_midnight, SchedulePlace *place);
