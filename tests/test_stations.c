#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "library/library_builder.h"
#include "memory_files.h"
#include "radio/station_file.h"
#include "radio/stations.h"

enum {
    BUILDER_MEMORY = 360 * 1024,
    SCRATCH_BYTES = 32 * 1024 * 1024,
    OUTPUT_BYTES = 256 * 1024,
    FOUR_MINUTES = 240000,
    JAZZ_TRACKS = 20,
    ROCK_TRACKS = 20,
    FOLK_TRACKS = 5,
    UNTAGGED_TRACKS = 16,
    DRIVE_TRACKS = 16,
    SPOKEN_TRACKS = 20,
    TRACKS = JAZZ_TRACKS + ROCK_TRACKS + FOLK_TRACKS + UNTAGGED_TRACKS
};

typedef struct Bytes {
    uint8_t *data;
    uint32_t size;
    uint32_t length;
} Bytes;

static Library library;
static Bytes output;
static Stations stations;
static StationTotals totals;

static bool bytes_read(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    Bytes *bytes = context;
    if (offset > bytes->size || length > bytes->size - offset) {
        return false;
    }
    memcpy(buffer, bytes->data + offset, length);
    return true;
}

static bool bytes_write(void *context, uint32_t offset, const void *data, uint32_t length)
{
    Bytes *bytes = context;
    if (offset > bytes->size || length > bytes->size - offset) {
        return false;
    }
    memcpy(bytes->data + offset, data, length);
    bytes->length = offset + length > bytes->length ? offset + length : bytes->length;
    return true;
}

static void add_album(LibraryBuilder *builder, const char *genre, const char *artist, uint16_t year,
                      int count)
{
    for (int number = 1; number <= count; number++) {
        char path[96];
        char title[32];
        snprintf(path, sizeof path, "%s/%s/%02d.flac", genre, artist, number);
        snprintf(title, sizeof title, "%s %d", artist, number);
        BuilderTrack track = {.path = path,
                              .title = title,
                              .artist = artist,
                              .album_artist = artist,
                              .album = artist,
                              .genre = genre,
                              .year = year,
                              .disc = 1,
                              .number = (uint8_t)number,
                              .duration_ms = FOUR_MINUTES};
        CHECK_EQUAL(BUILDER_OK, library_builder_add_track(builder, &track));
    }
}

static void add_spoken(LibraryBuilder *builder, const char *folder)
{
    for (int number = 1; number <= SPOKEN_TRACKS; number++) {
        char path[96];
        char title[32];
        snprintf(path, sizeof path, "%s/Narrator/%02d.mp3", folder, number);
        snprintf(title, sizeof title, "Chapter %d", number);
        BuilderTrack track = {.path = path,
                              .title = title,
                              .artist = "Narrator",
                              .album_artist = "Narrator",
                              .album = folder,
                              .genre = "Jazz",
                              .year = 1959,
                              .disc = 1,
                              .number = (uint8_t)number,
                              .duration_ms = FOUR_MINUTES};
        CHECK_EQUAL(BUILDER_OK, library_builder_add_track(builder, &track));
    }
}

static void build_library(void)
{
    static uint8_t memory[BUILDER_MEMORY];
    static Bytes scratch;
    if (output.data != NULL) {
        return;
    }
    scratch = (Bytes){.data = malloc(SCRATCH_BYTES), .size = SCRATCH_BYTES};
    output = (Bytes){.data = malloc(OUTPUT_BYTES), .size = OUTPUT_BYTES};
    LibraryBuilder builder;
    library_builder_init(
        &builder, memory, sizeof memory,
        (BuilderScratch){
            .read = bytes_read, .write = bytes_write, .context = &scratch, .size = SCRATCH_BYTES});
    add_album(&builder, "Jazz", "Blue Quartet", 1959, JAZZ_TRACKS);
    add_album(&builder, "Rock", "Loud Band", 1979, ROCK_TRACKS);
    add_album(&builder, "Folk", "Quiet Singer", 1971, FOLK_TRACKS);
    add_album(&builder, STATIONS_UNKNOWN_GENRE, "Tape Box", 0, UNTAGGED_TRACKS);
    add_spoken(&builder, "Audiobooks");
    add_spoken(&builder, "Podcasts");
    CHECK_EQUAL(BUILDER_OK, library_builder_begin_playlist(&builder, "Long drive", "Playlists"));
    for (int number = 1; number <= DRIVE_TRACKS; number++) {
        char entry[64];
        snprintf(entry, sizeof entry, "../Rock/Loud Band/%02d.flac", number);
        CHECK_EQUAL(BUILDER_OK, library_builder_playlist_entry(&builder, entry));
    }
    CHECK_EQUAL(BUILDER_OK, library_builder_begin_playlist(&builder, "Short", "Playlists"));
    CHECK_EQUAL(BUILDER_OK,
                library_builder_playlist_entry(&builder, "../Folk/Quiet Singer/01.flac"));
    uint32_t length = 0;
    CHECK_EQUAL(BUILDER_OK, library_builder_finish(&builder, (ByteSink){bytes_write, &output},
                                                   OUTPUT_BYTES, &length));
    CHECK_EQUAL(LIBRARY_OK, library_open(&library, (ByteSource){bytes_read, &output}, length));
    free(scratch.data);
}

static const Station *named(const char *name)
{
    for (int index = 0; index < stations.count; index++) {
        if (strcmp(stations.list[index].name, name) == 0) {
            return &stations.list[index];
        }
    }
    return NULL;
}

static void the_defaults_follow_the_music(void)
{
    build_library();
    stations_defaults(&stations, &library, &totals, (StationExtras){0});
    CHECK_EQUAL(6, stations.count);
    CHECK_EQUAL(STATION_EVERYTHING, stations.list[0].rule);
    CHECK(strcmp(stations.list[0].name, "Everything") == 0);
    CHECK_EQUAL((uint32_t)TRACKS * 240, stations.list[0].seconds);
    CHECK(named("Long drive") != NULL && named("Long drive")->mine);
    CHECK(named("Jazz") != NULL);
    CHECK(named("Rock") != NULL);
    CHECK(named("1970s") != NULL);
    CHECK(named("1950s") != NULL);
}

static void stations_under_an_hour_are_left_out(void)
{
    build_library();
    stations_defaults(&stations, &library, &totals, (StationExtras){0});
    CHECK(named("Short") == NULL);
    CHECK(named("Folk") == NULL);
    CHECK(named(STATIONS_UNKNOWN_GENRE) == NULL);
}

static void the_busier_decade_comes_first(void)
{
    build_library();
    stations_defaults(&stations, &library, &totals, (StationExtras){0});
    CHECK(strcmp(stations.list[4].name, "1970s") == 0);
    CHECK(strcmp(stations.list[5].name, "1950s") == 0);
}

static void top_picks_the_largest_in_order(void)
{
    uint32_t seconds[] = {4000, 9000, 100, 7000, 3600};
    int chosen[3];
    CHECK_EQUAL(3, stations_top(seconds, 5, 3, chosen));
    CHECK_EQUAL(1, chosen[0]);
    CHECK_EQUAL(3, chosen[1]);
    CHECK_EQUAL(0, chosen[2]);
}

static void only_ten_stations_show_on_the_band(void)
{
    Stations many = {.count = STATIONS_MOST};
    for (int index = 0; index < STATIONS_MOST; index++) {
        many.list[index].hidden = index >= STATIONS_VISIBLE_MOST;
    }
    int band[STATIONS_MOST];
    CHECK_EQUAL(STATIONS_VISIBLE_MOST, stations_visible(&many, band));
    CHECK_EQUAL(9, band[9]);
}

static int index_of(const char *name)
{
    const Station *station = named(name);
    return station == NULL ? -1 : (int)(station - stations.list);
}

static bool member_artist_is(StationMembers *members, uint32_t member, const char *artist)
{
    uint16_t track = 0;
    LibraryTrack record;
    LibraryGroup group;
    char name[32];
    return station_members_track(members, member, &track) &&
           library_read_track(&library, track, &record) &&
           library_read_group(&library, LIBRARY_ARTISTS, record.artist, &group) &&
           library_read_string(&library, group.name, name, sizeof name) &&
           strcmp(name, artist) == 0;
}

static void the_file_holds_each_stations_songs(void)
{
    build_library();
    memory_files_reset();
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    StationMembers members;
    CHECK(station_members_open(&members, &library, index_of("Everything")));
    CHECK_EQUAL(TRACKS, members.count);
    station_members_close(&members);
    CHECK(station_members_open(&members, &library, index_of("Jazz")));
    CHECK_EQUAL(JAZZ_TRACKS, members.count);
    CHECK(member_artist_is(&members, 0, "Blue Quartet"));
    station_members_close(&members);
    CHECK(station_members_open(&members, &library, index_of("1970s")));
    CHECK_EQUAL(ROCK_TRACKS + FOLK_TRACKS, members.count);
    station_members_close(&members);
    CHECK(station_members_open(&members, &library, index_of("Long drive")));
    CHECK_EQUAL(DRIVE_TRACKS, members.count);
    uint16_t first = 0;
    LibraryTrack track;
    CHECK(station_members_track(&members, 0, &first));
    CHECK(library_read_track(&library, first, &track));
    CHECK_EQUAL(1, track.number);
    CHECK(!station_members_track(&members, DRIVE_TRACKS, &first));
    station_members_close(&members);
    CHECK_EQUAL(0, memory_files_open_count());
}

static void the_station_list_loads_back(void)
{
    build_library();
    memory_files_reset();
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    Stations loaded;
    CHECK(station_file_load(&library, &loaded));
    CHECK_EQUAL(stations.count, loaded.count);
    for (int index = 0; index < stations.count; index++) {
        CHECK_EQUAL(stations.list[index].id, loaded.list[index].id);
        CHECK_EQUAL(stations.list[index].seconds, loaded.list[index].seconds);
        CHECK_EQUAL(stations.list[index].mine, loaded.list[index].mine);
        CHECK(strcmp(stations.list[index].name, loaded.list[index].name) == 0);
    }
    CHECK_EQUAL(0, memory_files_open_count());
}

static void a_file_for_another_library_is_ignored(void)
{
    build_library();
    memory_files_reset();
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    CHECK(memory_files_patch(STATION_FILE_PATH, 8, 0x5A));
    Stations loaded;
    CHECK(!station_file_load(&library, &loaded));
    CHECK_EQUAL(0, loaded.count);
    StationMembers members;
    CHECK(!station_members_open(&members, &library, 0));
    CHECK_EQUAL(0, memory_files_open_count());
}

static void a_station_plays_from_its_own_songs(void)
{
    build_library();
    memory_files_reset();
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    StationMembers members;
    CHECK(station_members_open(&members, &library, index_of("Jazz")));
    ScheduleSource source = station_members_source(&members);
    ScheduleWalk walk;
    SchedulePlace place;
    CHECK(schedule_at(&walk, source, stations.list[index_of("Jazz")].id, 3, 3600000, &place));
    LibraryTrack track;
    CHECK(library_read_track(&library, place.song.track, &track));
    LibraryTrack jazz;
    uint16_t first = 0;
    CHECK(station_members_track(&members, 0, &first));
    CHECK(library_read_track(&library, first, &jazz));
    CHECK_EQUAL(jazz.genre, track.genre);
    CHECK_EQUAL(FOUR_MINUTES, place.song.duration_ms);
    station_members_close(&members);
}

static void ids_come_from_the_name(void)
{
    CHECK_EQUAL(station_id(STATION_GENRE, "Jazz"), station_id(STATION_GENRE, "Jazz"));
    CHECK(station_id(STATION_GENRE, "Jazz") != station_id(STATION_ARTIST, "Jazz"));
    CHECK(station_id(STATION_GENRE, "Jazz") != station_id(STATION_GENRE, "Rock"));
}

static void moving_shifts_the_others(void)
{
    Stations band = {.count = 4};
    for (int index = 0; index < 4; index++) {
        band.list[index].subject = (uint16_t)index;
    }
    CHECK(stations_move(&band, 0, 2));
    CHECK_EQUAL(1, band.list[0].subject);
    CHECK_EQUAL(2, band.list[1].subject);
    CHECK_EQUAL(0, band.list[2].subject);
    CHECK(stations_move(&band, 3, 0));
    CHECK_EQUAL(3, band.list[0].subject);
    CHECK(!stations_move(&band, 0, 4));
    CHECK(stations_remove(&band, 0));
    CHECK_EQUAL(3, band.count);
    CHECK_EQUAL(1, band.list[0].subject);
}

static uint16_t artist_named(const char *name)
{
    uint32_t count = library_count(&library, LIBRARY_ARTISTS);
    for (uint32_t index = 0; index < count; index++) {
        LibraryGroup group;
        char text[32];
        if (library_read_group(&library, LIBRARY_ARTISTS, index, &group) &&
            library_read_string(&library, group.name, text, sizeof text) &&
            strcmp(text, name) == 0) {
            return (uint16_t)index;
        }
    }
    return LIBRARY_NONE;
}

static void edits_survive_a_rebuild(void)
{
    build_library();
    memory_files_reset();
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    int count = stations.count;
    stations.list[index_of("Jazz")].hidden = true;
    CHECK(stations_move(&stations, index_of("1950s"), 0));
    CHECK(station_file_save(&library, &stations));
    Stations before = stations;
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    CHECK_EQUAL(count, stations.count);
    for (int index = 0; index < count; index++) {
        CHECK(strcmp(before.list[index].name, stations.list[index].name) == 0);
        CHECK_EQUAL(before.list[index].hidden, stations.list[index].hidden);
        CHECK_EQUAL(before.list[index].id, stations.list[index].id);
    }
    CHECK(strcmp(stations.list[0].name, "1950s") == 0);
    CHECK(named("Jazz")->hidden);
}

static void an_added_station_plays_its_artist(void)
{
    build_library();
    memory_files_reset();
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    int count = stations.count;
    Station singer = {.rule = STATION_ARTIST,
                      .subject = artist_named("Quiet Singer"),
                      .mine = true,
                      .added = true};
    CHECK(station_name(&singer, &library));
    CHECK(station_file_add(&library, &stations, singer, NULL));
    CHECK_EQUAL(count + 1, stations.count);
    CHECK_EQUAL((uint32_t)FOLK_TRACKS * 240, stations.list[count].seconds);
    StationMembers members;
    CHECK(station_members_open(&members, &library, count));
    CHECK_EQUAL(FOLK_TRACKS, members.count);
    CHECK(member_artist_is(&members, FOLK_TRACKS - 1, "Quiet Singer"));
    station_members_close(&members);
    CHECK(station_members_open(&members, &library, index_of("Jazz")));
    CHECK(member_artist_is(&members, 0, "Blue Quartet"));
    station_members_close(&members);
    Stations loaded;
    CHECK(station_file_load(&library, &loaded));
    CHECK_EQUAL(count + 1, loaded.count);
    CHECK(loaded.list[count].added);
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    CHECK(named("Quiet Singer") != NULL && named("Quiet Singer")->added);
}

static void a_removed_station_frees_its_room(void)
{
    build_library();
    memory_files_reset();
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    Station singer = {
        .rule = STATION_ARTIST, .subject = artist_named("Quiet Singer"), .added = true};
    CHECK(station_name(&singer, &library));
    CHECK(station_file_add(&library, &stations, singer, NULL));
    uint32_t room = stations.list[stations.count - 1].first;
    CHECK(stations_remove(&stations, index_of("Quiet Singer")));
    CHECK(station_file_save(&library, &stations));
    Station band = {.rule = STATION_ARTIST, .subject = artist_named("Loud Band"), .added = true};
    CHECK(station_name(&band, &library));
    CHECK(station_file_add(&library, &stations, band, NULL));
    CHECK_EQUAL(room, stations.list[stations.count - 1].first);
    StationMembers members;
    CHECK(station_members_open(&members, &library, index_of("Loud Band")));
    CHECK_EQUAL(ROCK_TRACKS, members.count);
    CHECK(member_artist_is(&members, 0, "Loud Band"));
    station_members_close(&members);
}

static void a_lost_station_is_dropped_on_rebuild(void)
{
    build_library();
    Stations defaults;
    stations_defaults(&defaults, &library, &totals, (StationExtras){0});
    Stations saved = {.count = 2};
    saved.list[0] = (Station){.rule = STATION_PLAYLIST, .name = "Gone"};
    saved.list[1] = (Station){.rule = STATION_GENRE, .name = "Rock", .hidden = true};
    stations_merge(&saved, &defaults, &library);
    CHECK_EQUAL(defaults.count, saved.count);
    CHECK(strcmp(saved.list[0].name, "Rock") == 0);
    CHECK(saved.list[0].hidden);
    CHECK(!saved.list[1].hidden);
}

static void a_damaged_lineup_is_refused(void)
{
    static uint8_t bytes[STATION_LINEUP_BYTES];
    Stations back;
    build_library();
    stations_defaults(&stations, &library, &totals, (StationExtras){0});
    station_lineup_encode(&stations, bytes);
    CHECK(station_lineup_decode(bytes, &back));
    CHECK_EQUAL(stations.count, back.count);
    CHECK(strcmp(stations.list[1].name, back.list[1].name) == 0);
    bytes[20] ^= 1;
    CHECK(!station_lineup_decode(bytes, &back));
    CHECK_EQUAL(0, back.count);
}

static bool track_genre_is(const LibraryTrack *track, const char *genre)
{
    LibraryGroup group;
    char name[32];
    return library_read_group(&library, LIBRARY_GENRES, track->genre, &group) &&
           library_read_string(&library, group.name, name, sizeof name) && strcmp(name, genre) == 0;
}

static void fake_facts(void *context, uint16_t index, const LibraryTrack *track,
                       StationFacts *facts)
{
    (void)context;
    (void)index;
    facts->favorite = track_genre_is(track, "Jazz");
    facts->played = track_genre_is(track, "Rock");
    facts->late = track_genre_is(track, "Folk");
    facts->forgotten = false;
}

static void history_stations_follow_the_facts(void)
{
    build_library();
    memory_files_reset();
    StationFactsSource facts = {
        .extras = {.favorites = true, .history = true, .late_night = true},
        .facts = fake_facts,
    };
    CHECK(station_file_build(&library, &stations, &totals, &facts, NULL));
    CHECK(named("Favorites") != NULL);
    CHECK_EQUAL((uint32_t)JAZZ_TRACKS * 240, named("Favorites")->seconds);
    CHECK(named("Unplayed") != NULL);
    CHECK_EQUAL((uint32_t)(TRACKS - ROCK_TRACKS) * 240, named("Unplayed")->seconds);
    CHECK(named("Forgotten") == NULL);
    CHECK(named("Late night") == NULL);
    CHECK(index_of("Favorites") < index_of("Jazz"));
    CHECK(index_of("Unplayed") > index_of("1950s"));
    StationMembers members;
    CHECK(station_members_open(&members, &library, index_of("Favorites")));
    CHECK(member_artist_is(&members, 0, "Blue Quartet"));
    station_members_close(&members);
}

static void no_history_means_no_history_stations(void)
{
    build_library();
    memory_files_reset();
    CHECK(station_file_build(&library, &stations, &totals, NULL, NULL));
    CHECK(named("Favorites") == NULL);
    CHECK(named("Unplayed") == NULL);
}

int main(void)
{
    static const CheckCase cases[] = {
        history_stations_follow_the_facts,
        no_history_means_no_history_stations,
        the_defaults_follow_the_music,
        stations_under_an_hour_are_left_out,
        the_busier_decade_comes_first,
        top_picks_the_largest_in_order,
        only_ten_stations_show_on_the_band,
        the_file_holds_each_stations_songs,
        the_station_list_loads_back,
        a_file_for_another_library_is_ignored,
        a_station_plays_from_its_own_songs,
        ids_come_from_the_name,
        moving_shifts_the_others,
        edits_survive_a_rebuild,
        an_added_station_plays_its_artist,
        a_removed_station_frees_its_room,
        a_lost_station_is_dropped_on_rebuild,
        a_damaged_lineup_is_refused,
    };
    int result = check_run(cases, (int)(sizeof cases / sizeof cases[0]));
    memory_files_reset();
    return result;
}
