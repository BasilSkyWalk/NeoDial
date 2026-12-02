#include "radio/stations.h"

#include "core/string_builder.h"
#include "library/library_browse.h"

const char STATIONS_UNKNOWN_GENRE[] = "Unknown Genre";

uint32_t station_id(StationRule rule, uint16_t subject)
{
    return (uint32_t)rule << 16 | subject;
}

static uint16_t decade_of(uint16_t year)
{
    return year >= STATIONS_FIRST_DECADE ? (uint16_t)((year - STATIONS_FIRST_DECADE) / 10) : 0xFFFF;
}

bool station_includes(const Station *station, const LibraryTrack *track, uint16_t album_year)
{
    switch (station->rule) {
    case STATION_EVERYTHING:
        return true;
    case STATION_GENRE:
        return track->genre == station->subject;
    case STATION_DECADE:
        return decade_of(album_year) == station->subject;
    case STATION_ARTIST:
        return track->artist == station->subject;
    case STATION_PLAYLIST:
        return false;
    }
    return false;
}

uint16_t stations_album_year(const Library *library, uint16_t album, StationYears *years)
{
    LibraryAlbum record;
    if (album != years->album) {
        years->album = album;
        years->year = library_read_album(library, album, &record) ? record.year : 0;
    }
    return years->year;
}

void stations_count_music(const Library *library, StationTotals *totals)
{
    *totals = (StationTotals){0};
    uint32_t tracks = library_count(library, LIBRARY_TRACKS);
    StationYears years = {.album = LIBRARY_NONE};
    for (uint32_t index = 0; index < tracks; index++) {
        LibraryTrack track;
        if (!library_read_track(library, index, &track)) {
            continue;
        }
        uint32_t seconds = track.duration_ms / 1000;
        totals->everything += seconds;
        if (track.genre < STATIONS_GROUPS_MOST) {
            totals->genres[track.genre] += seconds;
        }
        uint16_t decade = decade_of(stations_album_year(library, track.album, &years));
        if (decade < STATIONS_DECADES_MOST) {
            totals->decades[decade] += seconds;
        }
    }
}

int stations_top(const uint32_t *seconds, int count, int wanted, int *chosen)
{
    int found = 0;
    for (int pick = 0; pick < wanted; pick++) {
        int best = -1;
        for (int index = 0; index < count; index++) {
            bool taken = false;
            for (int earlier = 0; earlier < found; earlier++) {
                taken = taken || chosen[earlier] == index;
            }
            if (!taken && seconds[index] >= STATIONS_MIN_SECONDS &&
                (best < 0 || seconds[index] > seconds[best])) {
                best = index;
            }
        }
        if (best < 0) {
            break;
        }
        chosen[found++] = best;
    }
    return found;
}

static Station *add(Stations *stations, StationRule rule, uint16_t subject, uint32_t seconds)
{
    if (stations->count >= STATIONS_MOST || seconds < STATIONS_MIN_SECONDS) {
        return NULL;
    }
    Station *station = &stations->list[stations->count++];
    *station = (Station){.id = station_id(rule, subject),
                         .rule = rule,
                         .subject = subject,
                         .hidden = stations->count > STATIONS_VISIBLE_MOST,
                         .seconds = seconds};
    return station;
}

static void name_from_group(Station *station, const Library *library, LibrarySection section)
{
    LibraryGroup group;
    station->name[0] = '\0';
    if (library_read_group(library, section, station->subject, &group) &&
        !library_read_string(library, group.name, station->name, sizeof station->name)) {
        station->name[0] = '\0';
    }
}

static uint32_t playlist_seconds(const Library *library, uint16_t playlist)
{
    BrowseQuery query = {.kind = BROWSE_PLAYLIST_TRACKS,
                         .group = LIBRARY_PLAYLISTS,
                         .subject = playlist,
                         .artist = LIBRARY_NONE};
    uint32_t count = browse_count(library, query);
    uint32_t seconds = 0;
    for (uint32_t position = 0; position < count; position++) {
        BrowseItem item;
        LibraryTrack track;
        if (browse_item(library, query, position, &item) &&
            library_read_track(library, item.index, &track)) {
            seconds += track.duration_ms / 1000;
        }
    }
    return seconds;
}

static void add_playlists(Stations *stations, const Library *library)
{
    BrowseQuery root = browse_root_query(BROWSE_PLAYLISTS);
    uint32_t count = browse_count(library, root);
    for (uint32_t position = 0; position < count; position++) {
        BrowseItem item;
        if (!browse_item(library, root, position, &item)) {
            continue;
        }
        Station *station =
            add(stations, STATION_PLAYLIST, item.index, playlist_seconds(library, item.index));
        if (station != NULL) {
            station->mine = true;
            name_from_group(station, library, LIBRARY_PLAYLISTS);
        }
    }
}

static bool same_text(const char *first, const char *second)
{
    while (*first != '\0' && *first == *second) {
        first++;
        second++;
    }
    return *first == *second;
}

static void add_genres(Stations *stations, const Library *library, StationTotals *totals)
{
    int chosen[STATIONS_GENRES];
    for (int index = 0; index < STATIONS_GROUPS_MOST; index++) {
        Station probe = {.subject = (uint16_t)index};
        if (totals->genres[index] != 0) {
            name_from_group(&probe, library, LIBRARY_GENRES);
            totals->genres[index] =
                same_text(probe.name, STATIONS_UNKNOWN_GENRE) ? 0 : totals->genres[index];
        }
    }
    int found = stations_top(totals->genres, STATIONS_GROUPS_MOST, STATIONS_GENRES, chosen);
    for (int index = 0; index < found; index++) {
        Station *station =
            add(stations, STATION_GENRE, (uint16_t)chosen[index], totals->genres[chosen[index]]);
        if (station != NULL) {
            name_from_group(station, library, LIBRARY_GENRES);
        }
    }
}

static void add_decades(Stations *stations, const StationTotals *totals)
{
    int chosen[STATIONS_DECADES];
    int found = stations_top(totals->decades, STATIONS_DECADES_MOST, STATIONS_DECADES, chosen);
    for (int index = 0; index < found; index++) {
        Station *station =
            add(stations, STATION_DECADE, (uint16_t)chosen[index], totals->decades[chosen[index]]);
        if (station != NULL) {
            StringBuilder builder = string_builder_make(station->name, sizeof station->name);
            string_builder_append_unsigned(&builder,
                                           (uint32_t)(STATIONS_FIRST_DECADE + 10 * chosen[index]));
            string_builder_append_char(&builder, 's');
        }
    }
}

void stations_defaults(Stations *stations, const Library *library, StationTotals *totals)
{
    *stations = (Stations){.count = 0};
    stations_count_music(library, totals);
    Station *everything = add(stations, STATION_EVERYTHING, 0, totals->everything);
    if (everything != NULL) {
        StringBuilder builder = string_builder_make(everything->name, sizeof everything->name);
        string_builder_append(&builder, "Everything");
    }
    add_playlists(stations, library);
    add_genres(stations, library, totals);
    add_decades(stations, totals);
}

int stations_visible(const Stations *stations, int *band)
{
    int count = 0;
    for (int index = 0; index < stations->count; index++) {
        if (!stations->list[index].hidden) {
            band[count++] = index;
        }
    }
    return count;
}
