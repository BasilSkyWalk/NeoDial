#include <stdbool.h>

#include "check.h"
#include "radio/band.h"
#include "radio/schedule.h"

enum {
    SONGS = 120,
    DAY = 20424
};

typedef struct Library {
    uint32_t durations[SONGS];
    uint16_t artists[SONGS];
} Library;

static bool song_at(void *context, uint32_t member, ScheduleSong *song)
{
    const Library *library = context;
    *song = (ScheduleSong){.track = (uint16_t)member,
                           .artist = library->artists[member],
                           .duration_ms = library->durations[member]};
    return true;
}

static Library varied(void)
{
    Library library;
    for (uint32_t member = 0; member < SONGS; member++) {
        library.durations[member] = 120000 + member * 1700 % 180000;
        library.artists[member] = (uint16_t)(100 + member);
    }
    library.artists[0] = 7;
    library.artists[1] = 7;
    return library;
}

static ScheduleSource source_of(Library *library)
{
    return (ScheduleSource){.count = SONGS, .song_at = song_at, .context = library};
}

static void the_order_is_a_bijection(void)
{
    Permutation order = permutation_make(SONGS, schedule_seed(3, DAY, 0));
    bool seen[SONGS] = {false};
    for (uint32_t index = 0; index < SONGS; index++) {
        uint32_t member = permutation_at(&order, index);
        CHECK(member < SONGS);
        CHECK(!seen[member]);
        seen[member] = true;
    }
}

static void the_same_station_day_and_time_play_the_same_song(void)
{
    Library library = varied();
    ScheduleWalk first = {0};
    ScheduleWalk second = {0};
    SchedulePlace a;
    SchedulePlace b;
    CHECK(schedule_at(&first, source_of(&library), 3, DAY, 13 * 3600000u + 1234, &a));
    CHECK(schedule_at(&second, source_of(&library), 3, DAY, 13 * 3600000u + 1234, &b));
    CHECK_EQUAL(a.song.track, b.song.track);
    CHECK_EQUAL(a.offset_ms, b.offset_ms);
    CHECK(a.offset_ms < a.song.duration_ms);
    CHECK_EQUAL(13 * 3600000u + 1234, a.start_ms + a.offset_ms);
}

static void another_day_or_station_plays_another_order(void)
{
    Library library = varied();
    ScheduleWalk walk = {0};
    SchedulePlace today;
    SchedulePlace tomorrow;
    SchedulePlace other;
    CHECK(schedule_at(&walk, source_of(&library), 3, DAY, 0, &today));
    CHECK(schedule_at(&walk, source_of(&library), 3, DAY + 1, 0, &tomorrow));
    CHECK(schedule_at(&walk, source_of(&library), 4, DAY, 0, &other));
    CHECK(today.song.track != tomorrow.song.track || today.song.track != other.song.track);
}

static void a_cached_lookup_matches_a_fresh_one(void)
{
    Library library = varied();
    ScheduleWalk cached = {0};
    SchedulePlace place;
    CHECK(schedule_at(&cached, source_of(&library), 5, DAY, 3600000, &place));
    for (uint32_t minute = 61; minute < 600; minute += 37) {
        ScheduleWalk fresh = {0};
        SchedulePlace again;
        SchedulePlace expected;
        CHECK(schedule_at(&cached, source_of(&library), 5, DAY, minute * 60000, &again));
        CHECK(schedule_at(&fresh, source_of(&library), 5, DAY, minute * 60000, &expected));
        CHECK_EQUAL(expected.song.track, again.song.track);
        CHECK_EQUAL(expected.offset_ms, again.offset_ms);
    }
}

static void no_artist_plays_twice_in_a_row(void)
{
    Library library = varied();
    for (uint32_t day = DAY; day < DAY + 40; day++) {
        ScheduleWalk walk;
        schedule_begin(&walk, source_of(&library), 9, day);
        uint16_t previous = 0;
        for (int step = 0; step < 3 * SONGS; step++) {
            CHECK(schedule_step(&walk, source_of(&library)));
            CHECK(step == 0 || walk.song.artist != previous);
            previous = walk.song.artist;
        }
    }
}

static void a_cycle_plays_every_song_once_even_with_swaps(void)
{
    Library library = varied();
    for (uint32_t day = DAY; day < DAY + 40; day++) {
        ScheduleWalk walk;
        schedule_begin(&walk, source_of(&library), 9, day);
        int plays[SONGS] = {0};
        for (int step = 0; step < SONGS; step++) {
            CHECK(schedule_step(&walk, source_of(&library)));
            plays[walk.song.track]++;
        }
        int missing = 0;
        for (int member = 0; member < SONGS; member++) {
            missing += plays[member] == 1 ? 0 : 1;
        }
        CHECK(missing <= 1);
    }
}

static void songs_without_a_length_do_not_stall_the_walk(void)
{
    Library library = varied();
    for (uint32_t member = 0; member < SONGS; member++) {
        library.durations[member] = 0;
    }
    ScheduleWalk walk = {0};
    SchedulePlace place;
    CHECK(schedule_at(&walk, source_of(&library), 2, DAY, 10500, &place));
    CHECK_EQUAL(10000, place.start_ms);
    CHECK_EQUAL(500, place.offset_ms);
}

static void stations_sit_nine_clicks_apart(void)
{
    CHECK_EQUAL(0, band_station_position(0));
    CHECK_EQUAL(18 * BAND_ONE, band_station_position(2));
    CHECK_EQUAL(-4 * BAND_ONE, band_lowest());
    CHECK_EQUAL(31 * BAND_ONE, band_highest(4));
    CHECK_EQUAL(31 * BAND_ONE, band_clamp(99 * BAND_ONE, 4));
}

static void the_needle_finds_the_nearest_station(void)
{
    BandNearest nearest = band_nearest(13 * BAND_ONE, 4);
    CHECK_EQUAL(1, nearest.station);
    CHECK_EQUAL(4 * BAND_ONE, nearest.distance);
    CHECK_EQUAL(0, band_nearest(-3 * BAND_ONE, 4).station);
    CHECK_EQUAL(3, band_nearest(31 * BAND_ONE, 4).station);
}

static void clarity_follows_the_spec(void)
{
    CHECK_EQUAL(BAND_ONE, band_clarity(0));
    CHECK_EQUAL(BAND_ONE, band_clarity(120));
    uint32_t one_off = band_clarity(BAND_ONE);
    uint32_t two_off = band_clarity(2 * BAND_ONE);
    CHECK(one_off > 580 && one_off < 620);
    CHECK(two_off > 130 && two_off < 160);
    CHECK_EQUAL(0, band_clarity(9 * BAND_ONE));
}

static void the_sound_crossfades_with_clarity(void)
{
    CHECK_EQUAL(0, band_static_gain(BAND_ONE));
    CHECK_EQUAL(300, band_static_gain(0));
    CHECK_EQUAL(900, band_station_gain(BAND_ONE));
    CHECK_EQUAL(0, band_station_gain(0));
    uint32_t half = band_station_gain(500);
    CHECK(half > 310 && half < 330);
}

int main(void)
{
    CHECK_RUN(the_order_is_a_bijection, the_same_station_day_and_time_play_the_same_song,
              another_day_or_station_plays_another_order, a_cached_lookup_matches_a_fresh_one,
              no_artist_plays_twice_in_a_row, a_cycle_plays_every_song_once_even_with_swaps,
              songs_without_a_length_do_not_stall_the_walk, stations_sit_nine_clicks_apart,
              the_needle_finds_the_nearest_station, clarity_follows_the_spec,
              the_sound_crossfades_with_clarity);
}
