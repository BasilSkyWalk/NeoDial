#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/player.h"
#include "radio/schedule.h"
#include "radio/stations.h"

typedef struct RadioClock {
    uint32_t day;
    uint32_t ms;
} RadioClock;

typedef struct StationCursor {
    int station;
    ScheduleWalk walk;
} StationCursor;

typedef struct StationAhead {
    uint16_t track;
    RadioClock starts;
} StationAhead;

typedef struct StationPlayer {
    bool active;
    bool live;
    int station;
    StationCursor cursor;
    uint16_t playing;
    uint16_t queued;
    bool has_queued;
    RadioClock queued_at;
} StationPlayer;

RadioClock radio_clock_now(uint32_t uptime_ms);
RadioClock radio_clock_after(RadioClock clock, uint32_t ms);
bool station_cursor_at(StationCursor *cursor, const Library *library, const Stations *stations,
                       int station, RadioClock clock, SchedulePlace *place);
void station_player_init(StationPlayer *radio);
bool station_player_tune(StationPlayer *radio, Player *player, const Stations *stations,
                         int station, RadioClock clock);
void station_player_follow(StationPlayer *radio, Player *player, const Stations *stations);
void station_player_leave(StationPlayer *radio);
int station_player_ahead(const StationPlayer *radio, const Library *library,
                         const Stations *stations, StationAhead *ahead, int most);
