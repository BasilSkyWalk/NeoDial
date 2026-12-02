#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/favorites_store.h"
#include "engine/listen_stats.h"
#include "library/library.h"
#include "radio/stations.h"

enum {
    HISTORY_FORGOTTEN_DAYS = 180,
    HISTORY_LATE_NIGHT_DAYS = 14
};

typedef struct HistoryFacts {
    const Library *library;
    FavoritesStore *favorites;
    ListenStats stats;
    uint32_t today;
    uint16_t album;
    bool album_forgotten;
} HistoryFacts;

StationFactsSource history_facts_open(HistoryFacts *facts, const Library *library, void *memory,
                                      uint32_t bytes, uint8_t zone, uint32_t today);
void history_facts_of(void *context, uint16_t index, const LibraryTrack *track,
                      StationFacts *facts);
