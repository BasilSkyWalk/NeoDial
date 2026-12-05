#include "neodial/song_favorites.h"

#include "engine/listen_stats.h"
#include "hal/storage.h"

const char SONG_FAVORITES_PATH[] = "/.echo/song_favorites.bin";

static bool read_songs(uint8_t *bytes, uint32_t *length)
{
    HalFile file;
    if (!hal_file_open(&file, SONG_FAVORITES_PATH)) {
        return false;
    }
    *length = file.size < FAVORITES_FILE_CAPACITY ? file.size : FAVORITES_FILE_CAPACITY;
    bool read = hal_file_read(file, 0, bytes, *length);
    hal_file_close(&file);
    return read;
}

void song_favorites_load(SongFavorites *songs, const Library *library)
{
    uint8_t bytes[FAVORITES_FILE_CAPACITY];
    uint32_t length = 0;
    songs->library = library;
    if (!read_songs(bytes, &length) || !favorites_decode(bytes, length, &songs->favorites)) {
        favorites_clear(&songs->favorites);
    }
}

bool song_favorites_contains(const SongFavorites *songs, uint16_t track)
{
    if (songs->library == NULL || songs->favorites.count == 0) {
        return false;
    }
    return favorites_contains(&songs->favorites, listen_stats_track_key(songs->library, track));
}

FavoriteResult song_favorites_toggle(SongFavorites *songs, uint16_t track)
{
    uint32_t key = listen_stats_track_key(songs->library, track);
    bool present = favorites_contains(&songs->favorites, key);
    if (!present && songs->favorites.count == FAVORITES_CAPACITY) {
        return (FavoriteResult){.change = FAVORITE_FULL, .saved = true};
    }
    favorites_toggle(&songs->favorites, key);
    uint8_t bytes[FAVORITES_FILE_CAPACITY];
    uint32_t length = favorites_encode(&songs->favorites, bytes);
    FavoriteChange change = present ? FAVORITE_REMOVED : FAVORITE_ADDED;
    return (FavoriteResult){.change = change,
                            .saved = hal_file_write(SONG_FAVORITES_PATH, bytes, length)};
}
