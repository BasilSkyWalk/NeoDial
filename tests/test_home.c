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

static void the_selector_stops_at_the_ends(void)
{
    Home home = playing_home();
    for (uint32_t click = 0; click < 20; click++) {
        home_turn(&home, 1, 100 + click * 10);
    }
    CHECK_EQUAL(HOME_SETTINGS, home.selected);
    for (uint32_t click = 0; click < 30; click++) {
        home_turn(&home, -1, 400 + click * 10);
    }
    CHECK_EQUAL(HOME_LIBRARY, home.selected);
}

static void clicks_past_the_end_do_not_nudge(void)
{
    Home home = playing_home();
    for (uint32_t click = 0; click < 20; click++) {
        home_turn(&home, 1, 100 + click * 10);
    }
    CHECK_EQUAL(0, home.nudge);
    home_turn(&home, 1, 400);
    CHECK_EQUAL(0, home.nudge);
    home_turn(&home, -1, 410);
    CHECK_EQUAL(-1, home.nudge);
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
              opposite_clicks_cancel_out, the_selector_stops_at_the_ends,
              clicks_past_the_end_do_not_nudge, the_readout_changes_only_once_the_pointer_settles,
              the_pointer_rests_a_nudge_past_its_source, waking_points_at_playing_or_radio,
              a_source_that_disappears_moves_the_pointer_to_radio);
}
