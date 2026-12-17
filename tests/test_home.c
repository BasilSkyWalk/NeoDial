#include "check.h"
#include "neodial/home.h"
#include "neodial/motion.h"

static Home playing_home(void)
{
    Home home;
    home_init(&home, home_sources(true, false, false), HOME_PLAYING, 0);
    return home;
}

static void sources_follow_the_spec_order_and_hide_what_is_missing(void)
{
    HomeSources all = home_sources(true, true, true);
    CHECK_EQUAL(7, all.count);
    CHECK_EQUAL(HOME_LIBRARY, all.list[0]);
    CHECK_EQUAL(HOME_SETTINGS, all.list[6]);
    HomeSources bare = home_sources(false, false, false);
    CHECK_EQUAL(4, bare.count);
    CHECK_EQUAL(HOME_LIBRARY, bare.list[0]);
    CHECK_EQUAL(HOME_SHELF, bare.list[1]);
    CHECK_EQUAL(HOME_RADIO, bare.list[2]);
}

static void one_click_nudges_but_does_not_change_the_source(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 100);
    CHECK_EQUAL(HOME_PLAYING, home.selected);
    CHECK_EQUAL(1, home.nudge);
}

static void two_clicks_the_same_way_move_one_source(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 100);
    home_turn(&home, 1, 200);
    CHECK_EQUAL(HOME_RADIO, home.selected);
    CHECK_EQUAL(0, home.nudge);
}

static void a_nudge_rests_until_the_next_click(void)
{
    Home home = playing_home();
    home_turn(&home, -1, 100);
    home_update(&home, 5000, MOTION_FRACTION_ONE);
    CHECK_EQUAL(-1, home.nudge);
    CHECK_EQUAL(HOME_PLAYING, home.selected);
    home_turn(&home, -1, 6000);
    CHECK_EQUAL(HOME_SHELF, home.selected);
}

static void opposite_clicks_cancel_out(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 100);
    home_turn(&home, -1, 150);
    CHECK_EQUAL(HOME_PLAYING, home.selected);
    CHECK_EQUAL(0, home.nudge);
}

static Home home_on(HomeSource source)
{
    Home home;
    home_init(&home, home_sources(true, false, false), source, 0);
    return home;
}

static void turning_on_from_settings_wraps_round_to_library(void)
{
    Home home = home_on(HOME_SETTINGS);
    home_turn(&home, 1, 100);
    CHECK_EQUAL(1, home.nudge);
    home_turn(&home, 1, 110);
    CHECK_EQUAL(HOME_LIBRARY, home.selected);
}

static void turning_back_from_library_wraps_round_to_settings(void)
{
    Home home = home_on(HOME_LIBRARY);
    home_turn(&home, -1, 100);
    home_turn(&home, -1, 110);
    CHECK_EQUAL(HOME_SETTINGS, home.selected);
}

static void a_whole_turn_comes_back_to_the_same_source(void)
{
    Home home = playing_home();
    for (uint32_t click = 0; click < 2 * 5; click++) {
        home_turn(&home, 1, 100 + click * 10);
    }
    CHECK_EQUAL(HOME_PLAYING, home.selected);
}

static void the_pointer_takes_the_short_way_round(void)
{
    Home home = home_on(HOME_SETTINGS);
    home_turn(&home, 1, 100);
    home_turn(&home, 1, 110);
    home_update(&home, 120, MOTION_FRACTION_ONE / 2);
    CHECK(home_distance(&home, 4 * MOTION_ONE, home.position) > 0);
    CHECK(home_distance(&home, home.position, 0) > 0);
    home_update(&home, 130, MOTION_FRACTION_ONE);
    CHECK_EQUAL(0, home.position);
}

static void distances_wrap_round_the_dial(void)
{
    Home home = playing_home();
    CHECK_EQUAL(MOTION_ONE, home_distance(&home, 4 * MOTION_ONE, 0));
    CHECK_EQUAL(-MOTION_ONE, home_distance(&home, 0, 4 * MOTION_ONE));
    CHECK_EQUAL(2 * MOTION_ONE, home_distance(&home, 0, 2 * MOTION_ONE));
}

static void the_readout_changes_only_once_the_pointer_settles(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 100);
    home_turn(&home, 1, 120);
    home_update(&home, 300, MOTION_FRACTION_ONE);
    CHECK_EQUAL(HOME_PLAYING, home.readout);
    CHECK_EQUAL(HOME_DIMMED_ALPHA, home_readout_alpha(&home, 300));
    home_update(&home, 341, MOTION_FRACTION_ONE);
    CHECK_EQUAL(HOME_RADIO, home.readout);
    CHECK_EQUAL(0, home_readout_alpha(&home, 341));
    CHECK_EQUAL(255, home_readout_alpha(&home, 341 + HOME_FADE_MS));
}

static void the_pointer_rests_a_nudge_past_its_source(void)
{
    Home home = playing_home();
    home_turn(&home, 1, 100);
    home_update(&home, 110, MOTION_FRACTION_ONE);
    CHECK_EQUAL(2 * MOTION_ONE + HOME_NUDGE, home.position);
}

static void waking_points_at_playing_or_radio(void)
{
    CHECK_EQUAL(HOME_PLAYING, home_wake_source(true));
    CHECK_EQUAL(HOME_RADIO, home_wake_source(false));
    Home home;
    home_init(&home, home_sources(false, false, false), HOME_PLAYING, 0);
    CHECK_EQUAL(HOME_RADIO, home.selected);
}

static void a_source_that_disappears_moves_the_pointer_to_radio(void)
{
    Home home = playing_home();
    home_set_sources(&home, home_sources(false, false, false));
    CHECK_EQUAL(HOME_RADIO, home.selected);
    CHECK_EQUAL(2 * MOTION_ONE, home.position);
}

int main(void)
{
    CHECK_RUN(sources_follow_the_spec_order_and_hide_what_is_missing,
              one_click_nudges_but_does_not_change_the_source,
              two_clicks_the_same_way_move_one_source, a_nudge_rests_until_the_next_click,
              opposite_clicks_cancel_out, turning_on_from_settings_wraps_round_to_library,
              turning_back_from_library_wraps_round_to_settings,
              a_whole_turn_comes_back_to_the_same_source, the_pointer_takes_the_short_way_round,
              distances_wrap_round_the_dial, the_readout_changes_only_once_the_pointer_settles,
              the_pointer_rests_a_nudge_past_its_source, waking_points_at_playing_or_radio,
              a_source_that_disappears_moves_the_pointer_to_radio);
}
