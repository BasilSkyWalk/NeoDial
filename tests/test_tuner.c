#include "check.h"
#include "neodial/motion.h"
#include "neodial/tuner.h"
#include "radio/band.h"

enum {
    STATIONS = 4
};

static void settle(Tuner *tuner, uint32_t now_ms)
{
    tuner_update(tuner, now_ms, MOTION_FRACTION_ONE);
}

static void it_opens_on_the_station_asked_for(void)
{
    Tuner tuner;
    tuner_open(&tuner, STATIONS, 2);
    CHECK_EQUAL(band_station_position(2), tuner.target);
    CHECK_EQUAL(2, tuner_nearest(&tuner));
    CHECK_EQUAL(BAND_ONE, tuner_clarity(&tuner));
    CHECK_EQUAL(TUNER_NO_STATION, tuner.locked);
}

static void turning_stops_at_the_ends_of_the_band(void)
{
    Tuner tuner;
    tuner_open(&tuner, STATIONS, 0);
    for (int click = 0; click < 20; click++) {
        tuner_turn(&tuner, -1, 0);
    }
    CHECK_EQUAL(band_lowest(), tuner.target);
    for (int click = 0; click < 100; click++) {
        tuner_turn(&tuner, 1, 0);
    }
    CHECK_EQUAL(band_highest(STATIONS), tuner.target);
}

static void resting_on_a_station_tunes_in_after_a_moment(void)
{
    Tuner tuner;
    tuner_open(&tuner, STATIONS, 0);
    for (int click = 0; click < BAND_CLICKS_PER_STATION; click++) {
        tuner_turn(&tuner, 1, 1000);
        settle(&tuner, 1000);
    }
    CHECK_EQUAL(TUNER_NO_STATION, tuner_ready(&tuner, 1000));
    CHECK_EQUAL(TUNER_NO_STATION, tuner_ready(&tuner, 1000 + TUNER_REST_MS - 1));
    CHECK_EQUAL(1, tuner_ready(&tuner, 1000 + TUNER_REST_MS));
}

static void passing_through_a_station_does_not_tune_in(void)
{
    Tuner tuner;
    tuner_open(&tuner, STATIONS, 0);
    uint32_t now_ms = 1000;
    for (int click = 0; click < 2 * BAND_CLICKS_PER_STATION - 2; click++) {
        tuner_turn(&tuner, 1, now_ms);
        settle(&tuner, now_ms);
        CHECK_EQUAL(TUNER_NO_STATION, tuner_ready(&tuner, now_ms));
        now_ms += 40;
    }
}

static void the_locked_station_is_not_tuned_again(void)
{
    Tuner tuner;
    tuner_open(&tuner, STATIONS, 1);
    settle(&tuner, 0);
    tuner.locked = 1;
    CHECK_EQUAL(TUNER_NO_STATION, tuner_ready(&tuner, 5000));
}

static void ok_snaps_to_the_nearest_station(void)
{
    Tuner tuner;
    tuner_open(&tuner, STATIONS, 1);
    tuner_turn(&tuner, 1, 0);
    tuner_turn(&tuner, 1, 0);
    tuner_turn(&tuner, 1, 0);
    CHECK(tuner_target_clarity(&tuner) < BAND_ONE);
    CHECK(tuner_snap(&tuner, 0));
    CHECK_EQUAL(band_station_position(1), tuner.target);
    CHECK(!tuner_snap(&tuner, 0));
}

static void an_empty_band_never_tunes(void)
{
    Tuner tuner;
    tuner_open(&tuner, 0, 0);
    tuner_turn(&tuner, 1, 0);
    settle(&tuner, 0);
    CHECK_EQUAL(TUNER_NO_STATION, tuner_ready(&tuner, 5000));
    CHECK(!tuner_snap(&tuner, 0));
    CHECK_EQUAL(TUNER_NO_STATION, tuner_nearest(&tuner));
}

static void a_station_describes_itself(void)
{
    Station decade = {.rule = STATION_DECADE, .seconds = 7200, .name = "1970s"};
    char text[64];
    tuner_describe(&decade, text, sizeof text);
    CHECK(text[0] == 'A');
    Station everything = {.rule = STATION_EVERYTHING, .seconds = 36000, .name = "Everything"};
    tuner_describe(&everything, text, sizeof text);
    CHECK(text[0] == 'Y');
}

int main(void)
{
    static const CheckCase cases[] = {
        it_opens_on_the_station_asked_for,
        turning_stops_at_the_ends_of_the_band,
        resting_on_a_station_tunes_in_after_a_moment,
        passing_through_a_station_does_not_tune_in,
        the_locked_station_is_not_tuned_again,
        ok_snaps_to_the_nearest_station,
        an_empty_band_never_tunes,
        a_station_describes_itself,
    };
    return check_run(cases, (int)(sizeof cases / sizeof cases[0]));
}
