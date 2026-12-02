#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "library/library.h"

enum {
    STATIONS_MOST = 16,
    STATIONS_VISIBLE_MOST = 10,
    STATIONS_MIN_SECONDS = 3600,
    STATIONS_GENRES = 3,
    STATIONS_DECADES = 3,
    STATIONS_NAME_BYTES = 32,
    STATIONS_GROUPS_MOST = 256,
    STATIONS_DECADES_MOST = 16,
    STATIONS_FIRST_DECADE = 1900
};

extern const char STATIONS_UNKNOWN_GENRE[];

typedef enum StationRule {
    STATION_EVERYTHING,
    STATION_PLAYLIST,
    STATION_GENRE,
    STATION_DECADE,
    STATION_ARTIST,
    STATION_FAVORITES,
    STATION_FORGOTTEN,
    STATION_UNPLAYED,
    STATION_LATE_NIGHT,
    STATION_RULE_COUNT
} StationRule;

typedef struct StationFacts {
    uint16_t year;
    bool favorite;
    bool played;
    bool late;
    bool forgotten;
} StationFacts;

typedef struct StationExtras {
    bool favorites;
    bool history;
    bool late_night;
} StationExtras;

typedef struct StationFactsSource {
    StationExtras extras;
    void (*facts)(void *context, uint16_t index, const LibraryTrack *track, StationFacts *facts);
    void *context;
} StationFactsSource;

typedef struct Station {
    uint32_t id;
    StationRule rule;
    uint16_t subject;
    bool hidden;
    bool mine;
    bool added;
    uint32_t seconds;
    uint32_t first;
    uint32_t members;
    char name[STATIONS_NAME_BYTES];
} Station;

typedef struct Stations {
    Station list[STATIONS_MOST];
    int count;
} Stations;

typedef struct StationTotals {
    uint32_t everything;
    uint32_t genres[STATIONS_GROUPS_MOST];
    uint32_t decades[STATIONS_DECADES_MOST];
} StationTotals;

typedef struct StationYears {
    uint16_t album;
    uint16_t year;
} StationYears;

uint16_t stations_album_year(const Library *library, uint16_t album, StationYears *years);
uint32_t station_id(StationRule rule, const char *name);
bool station_name(Station *station, const Library *library);
bool station_resolve(Station *station, const Library *library);
bool stations_same_text(const char *first, const char *second);
bool station_includes(const Station *station, const LibraryTrack *track, const StationFacts *facts);
bool station_needs_facts(StationRule rule);
void stations_count_music(const Library *library, StationTotals *totals);
int stations_top(const uint32_t *seconds, int count, int wanted, int *chosen);
void stations_defaults(Stations *stations, const Library *library, StationTotals *totals,
                       StationExtras extras);
int stations_visible(const Stations *stations, int *band);
int stations_find(const Stations *stations, StationRule rule, uint16_t subject);
void stations_merge(Stations *saved, const Stations *defaults, const Library *library);
bool stations_move(Stations *stations, int from, int to);
bool stations_remove(Stations *stations, int index);
