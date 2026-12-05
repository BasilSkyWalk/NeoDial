#include "radio/stations.h"

#include "core/hash.h"
#include "core/string_builder.h"
#include "library/library_browse.h"

const char STATIONS_UNKNOWN_GENRE[] = "Unknown Genre";

uint32_t station_id(StationRule rule, const char *name)
{
    uint8_t kind = (uint8_t)rule;
    uint32_t hash = hash_update(HASH_START, &kind, 1);
    for (const char *letter = name; *letter != '\0'; letter++) {
        hash = hash_update(hash, letter, 1);
    }
    return hash;
}

static uint16_t decade_of(uint16_t year)
{
    return year >= STATIONS_FIRST_DECADE ? (uint16_t)((year - STATIONS_FIRST_DECADE) / 10) : 0xFFFF;
}

bool station_needs_facts(StationRule rule)
{
    return rule >= STATION_FAVORITES;
}

bool station_includes(const Station *station, const LibraryTrack *track, const StationFacts *facts)
{
    switch (station->rule) {
    case STATION_EVERYTHING:
        return true;
    case STATION_GENRE:
        return track->genre == station->subject;
    case STATION_DECADE:
        return decade_of(facts->year) == station->subject;
    case STATION_ARTIST:
        return track->artist == station->subject;
    case STATION_FAVORITES:
        return facts->favorite;
    case STATION_FORGOTTEN:
        return facts->forgotten;
    case STATION_UNPLAYED:
        return !facts->played;
    case STATION_LATE_NIGHT:
        return facts->late;
    case STATION_PLAYLIST:
    case STATION_RULE_COUNT:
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
    uint32_t tracks = library_music_count(library, LIBRARY_TRACKS);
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

bool stations_same_text(const char *first, const char *second)
{
    while (*first != '\0' && *first == *second) {
        first++;
        second++;
    }
    return *first == *second;
}

static LibrarySection section_of(StationRule rule)
{
    switch (rule) {
    case STATION_PLAYLIST:
        return LIBRARY_PLAYLISTS;
    case STATION_GENRE:
        return LIBRARY_GENRES;
    case STATION_ARTIST:
        return LIBRARY_ARTISTS;
    case STATION_EVERYTHING:
    case STATION_DECADE:
    case STATION_FAVORITES:
    case STATION_FORGOTTEN:
    case STATION_UNPLAYED:
    case STATION_LATE_NIGHT:
    case STATION_RULE_COUNT:
        break;
    }
    return LIBRARY_STRINGS;
}

static bool group_name(const Library *library, LibrarySection section, uint32_t index, char *name)
{
    LibraryGroup group;
    if (library_read_group(library, section, index, &group) &&
        library_read_string(library, group.name, name, STATIONS_NAME_BYTES)) {
        return true;
    }
    name[0] = '\0';
    return false;
}

static const char *const FIXED_NAMES[STATION_RULE_COUNT] = {
    [STATION_EVERYTHING] = "Everything", [STATION_FAVORITES] = "Favorites",
    [STATION_FORGOTTEN] = "Forgotten",   [STATION_UNPLAYED] = "Unplayed",
    [STATION_LATE_NIGHT] = "Late night",
};

bool station_name(Station *station, const Library *library)
{
    StringBuilder builder = string_builder_make(station->name, sizeof station->name);
    switch (station->rule) {
    case STATION_EVERYTHING:
    case STATION_FAVORITES:
    case STATION_FORGOTTEN:
    case STATION_UNPLAYED:
    case STATION_LATE_NIGHT:
        string_builder_append(&builder, FIXED_NAMES[station->rule]);
        break;
    case STATION_RULE_COUNT:
        return false;
    case STATION_DECADE:
        string_builder_append_unsigned(&builder,
                                       (uint32_t)(STATIONS_FIRST_DECADE + 10 * station->subject));
        string_builder_append_char(&builder, 's');
        break;
    case STATION_PLAYLIST:
    case STATION_GENRE:
    case STATION_ARTIST:
        if (!group_name(library, section_of(station->rule), station->subject, station->name)) {
            return false;
        }
        break;
    }
    station->id = station_id(station->rule, station->name);
    return station->name[0] != '\0';
}

bool station_resolve(Station *station, const Library *library)
{
    LibrarySection section = section_of(station->rule);
    if (section == LIBRARY_STRINGS) {
        return true;
    }
    uint32_t count = library_count(library, section);
    for (uint32_t index = 0; index < count; index++) {
        char name[STATIONS_NAME_BYTES];
        if (group_name(library, section, index, name) && stations_same_text(name, station->name)) {
            station->subject = (uint16_t)index;
            return true;
        }
    }
    return false;
}

static Station *add(Stations *stations, StationRule rule, uint16_t subject, uint32_t seconds)
{
    if (stations->count >= STATIONS_MOST || seconds < STATIONS_MIN_SECONDS) {
        return NULL;
    }
    Station *station = &stations->list[stations->count++];
    *station = (Station){.rule = rule,
                         .subject = subject,
                         .hidden = stations->count > STATIONS_VISIBLE_MOST,
                         .seconds = seconds};
    return station;
}

static void add_named(Stations *stations, const Library *library, StationRule rule,
                      uint16_t subject, uint32_t seconds)
{
    Station *station = add(stations, rule, subject, seconds);
    if (station == NULL) {
        return;
    }
    station->mine = rule == STATION_PLAYLIST;
    if (!station_name(station, library)) {
        stations->count--;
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
        if (browse_item(library, root, position, &item)) {
            add_named(stations, library, STATION_PLAYLIST, item.index,
                      playlist_seconds(library, item.index));
        }
    }
}

static void add_genres(Stations *stations, const Library *library, StationTotals *totals)
{
    int chosen[STATIONS_GENRES];
    for (int index = 0; index < STATIONS_GROUPS_MOST; index++) {
        char name[STATIONS_NAME_BYTES];
        if (totals->genres[index] != 0 &&
            group_name(library, LIBRARY_GENRES, (uint32_t)index, name) &&
            stations_same_text(name, STATIONS_UNKNOWN_GENRE)) {
            totals->genres[index] = 0;
        }
    }
    int found = stations_top(totals->genres, STATIONS_GROUPS_MOST, STATIONS_GENRES, chosen);
    for (int index = 0; index < found; index++) {
        add_named(stations, library, STATION_GENRE, (uint16_t)chosen[index],
                  totals->genres[chosen[index]]);
    }
}

static void add_decades(Stations *stations, const Library *library, const StationTotals *totals)
{
    int chosen[STATIONS_DECADES];
    int found = stations_top(totals->decades, STATIONS_DECADES_MOST, STATIONS_DECADES, chosen);
    for (int index = 0; index < found; index++) {
        add_named(stations, library, STATION_DECADE, (uint16_t)chosen[index],
                  totals->decades[chosen[index]]);
    }
}

void stations_defaults(Stations *stations, const Library *library, StationTotals *totals,
                       StationExtras extras)
{
    *stations = (Stations){.count = 0};
    stations_count_music(library, totals);
    add_named(stations, library, STATION_EVERYTHING, 0, totals->everything);
    add_playlists(stations, library);
    if (extras.favorites) {
        add_named(stations, library, STATION_FAVORITES, 0, STATIONS_MIN_SECONDS);
    }
    add_genres(stations, library, totals);
    add_decades(stations, library, totals);
    if (extras.history) {
        add_named(stations, library, STATION_FORGOTTEN, 0, STATIONS_MIN_SECONDS);
        add_named(stations, library, STATION_UNPLAYED, 0, STATIONS_MIN_SECONDS);
    }
    if (extras.late_night) {
        add_named(stations, library, STATION_LATE_NIGHT, 0, STATIONS_MIN_SECONDS);
    }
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

int stations_find(const Stations *stations, StationRule rule, uint16_t subject)
{
    for (int index = 0; index < stations->count; index++) {
        if (stations->list[index].rule == rule && stations->list[index].subject == subject) {
            return index;
        }
    }
    return -1;
}

void stations_merge(Stations *saved, const Stations *defaults, const Library *library)
{
    int total = saved->count;
    int visible = 0;
    saved->count = 0;
    for (int index = 0; index < total; index++) {
        Station station = saved->list[index];
        if (!station_resolve(&station, library) ||
            stations_find(saved, station.rule, station.subject) >= 0) {
            continue;
        }
        int known = stations_find(defaults, station.rule, station.subject);
        station.seconds = known >= 0 ? defaults->list[known].seconds : 0;
        station.id = station_id(station.rule, station.name);
        saved->list[saved->count++] = station;
        visible += station.hidden ? 0 : 1;
    }
    for (int index = 0; index < defaults->count && saved->count < STATIONS_MOST; index++) {
        Station station = defaults->list[index];
        if (stations_find(saved, station.rule, station.subject) >= 0) {
            continue;
        }
        station.hidden = visible >= STATIONS_VISIBLE_MOST;
        visible += station.hidden ? 0 : 1;
        saved->list[saved->count++] = station;
    }
    if (visible == 0 && saved->count > 0) {
        saved->list[0].hidden = false;
    }
}

bool stations_move(Stations *stations, int from, int to)
{
    if (from < 0 || from >= stations->count || to < 0 || to >= stations->count) {
        return false;
    }
    Station moving = stations->list[from];
    int step = to > from ? 1 : -1;
    for (int index = from; index != to; index += step) {
        stations->list[index] = stations->list[index + step];
    }
    stations->list[to] = moving;
    return true;
}

bool stations_remove(Stations *stations, int index)
{
    if (index < 0 || index >= stations->count) {
        return false;
    }
    for (int at = index; at + 1 < stations->count; at++) {
        stations->list[at] = stations->list[at + 1];
    }
    stations->count--;
    return true;
}
