#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/favorites_store.h"
#include "engine/listen_stats.h"
#include "library/library.h"
#include "neodial/song_favorites.h"
#include "radio/stations.h"

enum {
    HISTORY_FORGOTTEN_DAYS = 180,
    HISTORY_LATE_NIGHT_DAYS = 14
};

typedef struct HistoryFacts {
    const Library *library;
    FavoritesStore *favorites;
    const SongFavorites *songs;
    ListenStats stats;
    uint32_t today;
    uint16_t album;
    bool album_forgotten;
} HistoryFacts;

typedef struct HistoryFactsPlace {
    const Library *library;
    const SongFavorites *songs;
    uint8_t zone;
    uint32_t today;
} HistoryFactsPlace;

StationFactsSource history_facts_open(HistoryFacts *facts, HistoryFactsPlace place, void *memory,
                                      uint32_t bytes);
void history_facts_of(void *context, uint16_t index, const LibraryTrack *track,
                      StationFacts *facts);
