#include "neodial/history_facts.h"

#include <stddef.h>

enum {
    ALIGN = 8
};

static bool album_forgotten(HistoryFacts *facts, uint16_t album)
{
    LibraryAlbum record;
    if (facts->today == 0 || !library_read_album(facts->library, album, &record)) {
        return false;
    }
    uint32_t last = LISTEN_STATS_NO_DAY;
    for (uint32_t track = record.first_track;
         track < (uint32_t)record.first_track + record.track_count; track++) {
        const ListenStat *stat = listen_stats_find(
            &facts->stats, listen_stats_track_key(facts->library, (uint16_t)track));
        if (stat != NULL && stat->last_day > last) {
            last = stat->last_day;
        }
    }
    return last != LISTEN_STATS_NO_DAY && facts->today > last + HISTORY_FORGOTTEN_DAYS;
}

void history_facts_of(void *context, uint16_t index, const LibraryTrack *track, StationFacts *facts)
{
    HistoryFacts *history = context;
    if (history->favorites != NULL) {
        facts->favorite = favorites_store_contains_album(history->favorites, track->album);
    }
    if (!facts->favorite && history->songs != NULL) {
        facts->favorite = song_favorites_contains(history->songs, index);
    }
    if (history->stats.plays == 0) {
        return;
    }
    const ListenStat *stat =
        listen_stats_find(&history->stats, listen_stats_track_key(history->library, index));
    facts->played = stat != NULL;
    facts->late = listen_stats_mostly_late(stat);
    if (track->album != history->album) {
        history->album = track->album;
        history->album_forgotten = album_forgotten(history, track->album);
    }
    facts->forgotten = history->album_forgotten;
}

StationFactsSource history_facts_open(HistoryFacts *facts, HistoryFactsPlace place, void *memory,
                                      uint32_t bytes)
{
    const Library *library = place.library;
    uint32_t today = place.today;
    *facts = (HistoryFacts){
        .library = library, .songs = place.songs, .today = today, .album = LIBRARY_NONE};
    uint32_t store_bytes = ((uint32_t)sizeof(FavoritesStore) + ALIGN - 1) / ALIGN * ALIGN;
    if (memory == NULL || bytes <= store_bytes) {
        return (StationFactsSource){.facts = NULL};
    }
    facts->favorites = memory;
    favorites_store_load(facts->favorites, library);
    (void)listen_stats_load(&facts->stats, (uint8_t *)memory + store_bytes, bytes - store_bytes,
                            place.zone);
    bool timed = today != 0 && listen_stats_days_covered(&facts->stats) >= HISTORY_LATE_NIGHT_DAYS;
    bool songs = place.songs != NULL && place.songs->favorites.count > 0;
    StationExtras extras = {.favorites = facts->favorites->favorites.count > 0 || songs,
                            .history = facts->stats.plays > 0,
                            .late_night = timed};
    return (StationFactsSource){.extras = extras, .facts = history_facts_of, .context = facts};
}
