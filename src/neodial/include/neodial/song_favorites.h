#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/favorites_store.h"
#include "library/favorites.h"
#include "library/library.h"

extern const char SONG_FAVORITES_PATH[];

typedef struct SongFavorites {
    Favorites favorites;
    const Library *library;
} SongFavorites;

void song_favorites_load(SongFavorites *songs, const Library *library);
bool song_favorites_contains(const SongFavorites *songs, uint16_t track);
FavoriteResult song_favorites_toggle(SongFavorites *songs, uint16_t track);
