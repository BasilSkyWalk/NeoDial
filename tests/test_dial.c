#include "check.h"
#include "neodial/dial.h"
#include "neodial/motion.h"

static DialContext song(uint32_t now_ms)
{
    return (DialContext){.now_ms = now_ms,
                         .track = 7,
                         .position_ms = 60000,
                         .duration_ms = 562000,
                         .mode = DIAL_MODE_OFF,
                         .earlier = 3,
                         .later = 4};
}

static Dial raised(void)
{
    Dial dial;
    dial_init(&dial);
    DialContext context = song(0);
    dial_turn(&dial, 1, false, &context);
    return dial;
}

static void settle(Dial *dial, DialContext context)
{
    dial_update(dial, &context, MOTION_FRACTION_ONE);
}

static void the_first_click_only_raises_the_arc_and_ok_pauses(void)
{
    Dial dial = raised();
    CHECK(dial.up);
    CHECK_EQUAL(DIAL_STOP_PLAY, dial_stop(&dial));
    DialContext context = song(10);
    CHECK_EQUAL(DIAL_PAUSE, dial_ok(&dial, &context).effect);
    Dial down;
    dial_init(&down);
    CHECK_EQUAL(DIAL_PAUSE, dial_ok(&down, &context).effect);
}

static void stops_loop_both_ways(void)
{
    Dial dial = raised();
    DialContext context = song(10);
    dial_turn(&dial, -1, false, &context);
    CHECK_EQUAL(DIAL_STOP_FAVOURITE, dial_stop(&dial));
    dial_turn(&dial, 2, false, &context);
    CHECK_EQUAL(DIAL_STOP_POSITION, dial_stop(&dial));
    for (int click = 0; click < DIAL_STOPS; click++) {
        dial_turn(&dial, 1, false, &context);
    }
    CHECK_EQUAL(DIAL_STOP_POSITION, dial_stop(&dial));
}

static Dial grabbed(DialStop stop, DialContext context)
{
    Dial dial = raised();
    dial_turn(&dial, (int)stop, false, &context);
    CHECK_EQUAL(DIAL_NOTHING, dial_ok(&dial, &context).effect);
    return dial;
}

static DialResult rest(Dial *dial, uint32_t now_ms)
{
    DialContext context = song(now_ms);
    return dial_update(dial, &context, MOTION_FRACTION_ONE);
}

static void position_jumps_once_the_wheel_rests(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_POSITION, context);
    CHECK_EQUAL(DIAL_GRAB_POSITION, dial.grab);
    for (int click = 0; click < 4; click++) {
        dial_turn(&dial, 1, false, &context);
    }
    CHECK(dial_waiting(&dial));
    CHECK_EQUAL(DIAL_NOTHING, rest(&dial, 10 + DIAL_SETTLE_MS - 1).effect);
    DialResult result = rest(&dial, 10 + DIAL_SETTLE_MS);
    CHECK_EQUAL(DIAL_SEEK, result.effect);
    CHECK_EQUAL(60000 + 4 * (562000 / DIAL_SEEK_TICKS), result.position_ms);
    CHECK(!dial_waiting(&dial));
    CHECK_EQUAL(DIAL_GRAB_POSITION, dial.grab);
    CHECK_EQUAL(DIAL_NOTHING, rest(&dial, 10 + DIAL_SETTLE_MS + 100).effect);
}

static void position_back_on_the_start_mark_undoes_a_jump(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_POSITION, context);
    dial_turn(&dial, 1, false, &context);
    CHECK_EQUAL(DIAL_SEEK, rest(&dial, 10 + DIAL_SETTLE_MS).effect);
    context = song(1000);
    dial_turn(&dial, -1, false, &context);
    DialResult result = rest(&dial, 1000 + DIAL_SETTLE_MS);
    CHECK_EQUAL(DIAL_SEEK, result.effect);
    CHECK_EQUAL(60000, result.position_ms);
}

static void position_out_and_back_before_resting_does_not_seek(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_POSITION, context);
    dial_turn(&dial, 1, true, &context);
    dial_turn(&dial, -1, true, &context);
    CHECK_EQUAL(DIAL_NOTHING, rest(&dial, 10 + DIAL_SETTLE_MS).effect);
    CHECK_EQUAL(DIAL_NOTHING, dial_ok(&dial, &context).effect);
}

static void ok_jumps_at_once_and_lets_go(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_POSITION, context);
    dial_turn(&dial, 1, false, &context);
    CHECK_EQUAL(DIAL_SEEK, dial_ok(&dial, &context).effect);
    CHECK_EQUAL(DIAL_FREE, dial.grab);
    CHECK_EQUAL(DIAL_STOP_PLAY, dial_stop(&dial));
}

static void position_stays_inside_the_song(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_POSITION, context);
    for (int click = 0; click < 40; click++) {
        dial_turn(&dial, -1, false, &context);
    }
    CHECK_EQUAL(0, dial_marker_ms(&dial, dial.marker));
    for (int click = 0; click < 80; click++) {
        dial_turn(&dial, 1, true, &context);
    }
    CHECK_EQUAL(562000 - DIAL_TAIL_MS, dial_marker_ms(&dial, dial.marker));
}

static void a_song_change_lets_go(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_POSITION, context);
    context.track = 8;
    settle(&dial, context);
    CHECK_EQUAL(DIAL_FREE, dial.grab);
}

static void queue_turning_only_browses_and_ok_plays(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_QUEUE, context);
    CHECK_EQUAL(DIAL_GRAB_QUEUE, dial.grab);
    dial_turn(&dial, 1, false, &context);
    dial_turn(&dial, 1, false, &context);
    CHECK_EQUAL(2, dial.queue);
    CHECK_EQUAL(DIAL_NOTHING, rest(&dial, 10 + DIAL_SETTLE_MS).effect);
    DialResult result = dial_ok(&dial, &context);
    CHECK_EQUAL(DIAL_PLAY_NOW, result.effect);
    CHECK_EQUAL(2, result.queue_offset);
    CHECK_EQUAL(DIAL_FREE, dial.grab);
}

static void queue_lets_go_by_itself_without_playing(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_QUEUE, context);
    dial_turn(&dial, 1, false, &context);
    CHECK_EQUAL(DIAL_NOTHING, rest(&dial, 10 + DIAL_QUEUE_IDLE_MS - 1).effect);
    CHECK_EQUAL(DIAL_GRAB_QUEUE, dial.grab);
    CHECK_EQUAL(DIAL_NOTHING, rest(&dial, 10 + DIAL_QUEUE_IDLE_MS).effect);
    CHECK_EQUAL(DIAL_FREE, dial.grab);
    CHECK(!dial.up);
    CHECK_EQUAL(0, dial.queue);
}

static void queue_stops_at_the_ends_and_ok_on_now_lets_go(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_QUEUE, context);
    for (int click = 0; click < 9; click++) {
        dial_turn(&dial, -1, false, &context);
    }
    CHECK_EQUAL(-3, dial.queue);
    for (int click = 0; click < 9; click++) {
        dial_turn(&dial, 1, false, &context);
    }
    CHECK_EQUAL(4, dial.queue);
    dial_turn(&dial, -4, false, &context);
    CHECK_EQUAL(DIAL_NOTHING, dial_ok(&dial, &context).effect);
    CHECK_EQUAL(DIAL_FREE, dial.grab);
}

static void each_mode_is_an_engine_pair(void)
{
    CHECK_EQUAL(DIAL_MODE_OFF, dial_mode_of(0, 0));
    CHECK_EQUAL(DIAL_MODE_SHUFFLE_SONGS, dial_mode_of(1, 2));
    CHECK_EQUAL(DIAL_MODE_SHUFFLE_ALBUMS, dial_mode_of(2, 2));
    CHECK_EQUAL(DIAL_MODE_REPEAT_ALL, dial_mode_of(0, 2));
    CHECK_EQUAL(DIAL_MODE_REPEAT_ONE, dial_mode_of(0, 1));
    CHECK_EQUAL(DIAL_MODE_SHUFFLE_SONGS, dial_mode_of(1, 0));
}

static void shuffle_albums_is_hidden_in_one_album_unless_current(void)
{
    DialMode modes[DIAL_MODES];
    CHECK_EQUAL(5, dial_modes(false, DIAL_MODE_OFF, modes));
    CHECK_EQUAL(4, dial_modes(true, DIAL_MODE_OFF, modes));
    CHECK_EQUAL(DIAL_MODE_REPEAT_ALL, modes[2]);
    CHECK_EQUAL(5, dial_modes(true, DIAL_MODE_SHUFFLE_ALBUMS, modes));
}

static void the_mode_scale_starts_on_the_current_mode(void)
{
    DialContext context = song(10);
    context.single_album = true;
    context.mode = DIAL_MODE_REPEAT_ALL;
    Dial dial = grabbed(DIAL_STOP_MODE, context);
    CHECK_EQUAL(DIAL_GRAB_MODE, dial.grab);
    CHECK_EQUAL(DIAL_NOTHING, dial_ok(&dial, &context).effect);
    dial = grabbed(DIAL_STOP_MODE, context);
    dial_turn(&dial, 1, false, &context);
    DialResult result = dial_ok(&dial, &context);
    CHECK_EQUAL(DIAL_SET_MODE, result.effect);
    CHECK_EQUAL(DIAL_MODE_REPEAT_ONE, result.mode);
}

static void a_mode_is_set_when_the_wheel_rests_on_it(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_MODE, context);
    dial_turn(&dial, 1, false, &context);
    context = song(200);
    dial_turn(&dial, 1, false, &context);
    CHECK_EQUAL(DIAL_NOTHING, rest(&dial, 200 + DIAL_SETTLE_MS - 1).effect);
    DialResult result = rest(&dial, 200 + DIAL_SETTLE_MS);
    CHECK_EQUAL(DIAL_SET_MODE, result.effect);
    CHECK_EQUAL(DIAL_MODE_SHUFFLE_ALBUMS, result.mode);
    context = song(1000);
    context.mode = DIAL_MODE_SHUFFLE_ALBUMS;
    context.single_album = true;
    dial_turn(&dial, 1, false, &context);
    result = rest(&dial, 1000 + DIAL_SETTLE_MS);
    CHECK_EQUAL(DIAL_MODE_REPEAT_ALL, result.mode);
}

static void shuffle_repeat_is_refused_on_a_station(void)
{
    DialContext context = song(10);
    context.station = true;
    Dial dial = raised();
    dial_turn(&dial, DIAL_STOP_MODE, false, &context);
    CHECK_EQUAL(DIAL_NOT_ON_STATION, dial_ok(&dial, &context).effect);
    CHECK_EQUAL(DIAL_FREE, dial.grab);
}

static void favourite_toggles_and_springs_back(void)
{
    DialContext context = song(10);
    Dial dial = raised();
    dial_turn(&dial, -1, false, &context);
    CHECK_EQUAL(DIAL_FAVOURITE, dial_ok(&dial, &context).effect);
    CHECK_EQUAL(DIAL_STOP_PLAY, dial_stop(&dial));
}

static void the_arc_sinks_after_2_s_and_a_grab_lets_go_after_3_s(void)
{
    Dial dial = raised();
    settle(&dial, song(DIAL_IDLE_MS - 1));
    CHECK(dial.up);
    settle(&dial, song(DIAL_IDLE_MS));
    CHECK(!dial.up);
    DialContext context = song(10);
    dial = grabbed(DIAL_STOP_POSITION, context);
    CHECK_EQUAL(255, dial_release_alpha(&dial, 10 + DIAL_GRAB_IDLE_MS - DIAL_RELEASE_FADE_MS));
    CHECK_EQUAL(DIAL_RELEASE_ALPHA, dial_release_alpha(&dial, 10 + DIAL_GRAB_IDLE_MS));
    settle(&dial, song(10 + DIAL_GRAB_IDLE_MS - 1));
    CHECK_EQUAL(DIAL_GRAB_POSITION, dial.grab);
    settle(&dial, song(10 + DIAL_GRAB_IDLE_MS));
    CHECK_EQUAL(DIAL_FREE, dial.grab);
    CHECK(!dial.up);
    dial = grabbed(DIAL_STOP_QUEUE, context);
    dial_drop(&dial);
    CHECK(!dial.up);
    CHECK_EQUAL(DIAL_FREE, dial.grab);
    CHECK_EQUAL(DIAL_STOP_PLAY, dial_stop(&dial));
}

static void a_volume_tap_raises_the_volume_scale_for_a_moment(void)
{
    Dial dial;
    dial_init(&dial);
    dial_show_volume(&dial, 20, 100);
    CHECK(dial_showing_volume(&dial, 100));
    settle(&dial, song(100 + DIAL_VOLUME_MS - 1));
    CHECK(dial.up);
    settle(&dial, song(100 + DIAL_VOLUME_MS));
    CHECK(!dial.up);
}

static void a_volume_tap_while_grabbed_keeps_the_grab(void)
{
    DialContext context = song(10);
    Dial dial = grabbed(DIAL_STOP_POSITION, context);
    dial_show_volume(&dial, 21, 20);
    CHECK(dial_showing_volume(&dial, 20));
    settle(&dial, song(20 + DIAL_VOLUME_MS));
    CHECK_EQUAL(DIAL_GRAB_POSITION, dial.grab);
    CHECK(dial.up);
}

int main(void)
{
    CHECK_RUN(
        the_first_click_only_raises_the_arc_and_ok_pauses, stops_loop_both_ways,
        position_jumps_once_the_wheel_rests, position_back_on_the_start_mark_undoes_a_jump,
        position_out_and_back_before_resting_does_not_seek, ok_jumps_at_once_and_lets_go,
        position_stays_inside_the_song, a_song_change_lets_go,
        queue_turning_only_browses_and_ok_plays, queue_lets_go_by_itself_without_playing,
        queue_stops_at_the_ends_and_ok_on_now_lets_go, a_mode_is_set_when_the_wheel_rests_on_it,
        each_mode_is_an_engine_pair, shuffle_albums_is_hidden_in_one_album_unless_current,
        the_mode_scale_starts_on_the_current_mode, shuffle_repeat_is_refused_on_a_station,
        favourite_toggles_and_springs_back, the_arc_sinks_after_2_s_and_a_grab_lets_go_after_3_s,
        a_volume_tap_raises_the_volume_scale_for_a_moment,
        a_volume_tap_while_grabbed_keeps_the_grab);
}
