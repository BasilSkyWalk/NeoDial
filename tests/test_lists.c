#include "check.h"
#include "fosios/motion.h"
#include "fosios/now_playing.h"
#include "fosios/pointer_list.h"
#include "fosios/shelf.h"

static void a_list_starts_on_its_selection_and_stays_inside(void)
{
    PointerList list;
    pointer_list_init(&list, 5, 9);
    CHECK_EQUAL(4, list.selected);
    pointer_list_turn(&list, 3);
    CHECK_EQUAL(4, list.selected);
    pointer_list_turn(&list, -10);
    CHECK_EQUAL(0, list.selected);
}

static void a_list_eases_to_its_selection(void)
{
    PointerList list;
    pointer_list_init(&list, 10, 0);
    pointer_list_turn(&list, 2);
    pointer_list_update(&list, MOTION_FRACTION_ONE / 2);
    CHECK(list.position > 0 && list.position < 2 * MOTION_ONE);
    for (int frame = 0; frame < 60; frame++) {
        pointer_list_update(&list, motion_ease_fraction(16, false));
    }
    CHECK_EQUAL(2 * MOTION_ONE, list.position);
    CHECK_EQUAL(0, pointer_list_offset(&list, 2));
}

static void an_empty_list_has_nothing_to_select(void)
{
    PointerList list;
    pointer_list_init(&list, 0, 0);
    pointer_list_turn(&list, 1);
    CHECK_EQUAL(0, list.selected);
}

static NowPlaying playing_with(int before, int after)
{
    NowPlaying screen = {0};
    for (int offset = -before; offset <= after; offset++) {
        now_playing_track(&screen, offset)->valid = true;
    }
    now_playing_open(&screen);
    return screen;
}

static void preview_stops_where_the_queue_stops(void)
{
    NowPlaying screen = playing_with(0, 2);
    CHECK(now_playing_turn(&screen, 1, 0));
    CHECK(now_playing_turn(&screen, 1, 0));
    CHECK(!now_playing_turn(&screen, 1, 0));
    CHECK_EQUAL(2, screen.preview);
}

static void preview_cannot_go_before_the_first_song(void)
{
    NowPlaying screen = playing_with(0, 3);
    CHECK(!now_playing_turn(&screen, -1, 0));
    CHECK_EQUAL(0, screen.preview);
    CHECK_EQUAL(-NOW_PLAYING_BUMP, screen.preview_position);
    for (int frame = 0; frame < 60; frame++) {
        now_playing_update(&screen, 0, motion_ease_fraction(16, false));
    }
    CHECK_EQUAL(0, screen.preview_position);
}

static void a_click_at_the_end_keeps_the_preview_open(void)
{
    NowPlaying screen = playing_with(0, 1);
    CHECK(now_playing_turn(&screen, 1, 1000));
    CHECK(!now_playing_turn(&screen, 1, 3000));
    CHECK_EQUAL(3000u + NOW_PLAYING_PREVIEW_MS, screen.preview_until_ms);
}

static void preview_slides_back_after_4000_ms(void)
{
    NowPlaying screen = playing_with(1, 3);
    CHECK(now_playing_turn(&screen, -1, 1000));
    now_playing_update(&screen, 5000, MOTION_FRACTION_ONE);
    CHECK(now_playing_previewing(&screen));
    now_playing_update(&screen, 5001, MOTION_FRACTION_ONE);
    CHECK(!now_playing_previewing(&screen));
    CHECK_EQUAL(0, screen.preview_position);
}

static void seeking_speeds_up_the_longer_it_is_held(void)
{
    NowPlaying screen = playing_with(0, 0);
    screen.seeking = 1;
    screen.seek_started_ms = 1000;
    CHECK_EQUAL(8, now_playing_seek_rate(&screen, 2499));
    CHECK_EQUAL(20, now_playing_seek_rate(&screen, 2500));
    CHECK_EQUAL(20, now_playing_seek_rate(&screen, 3999));
    CHECK_EQUAL(40, now_playing_seek_rate(&screen, 4000));
}

static void shelf_letters_come_from_the_first_letter(void)
{
    CHECK_EQUAL('A', shelf_letter_of("Afterglow"));
    CHECK_EQUAL('Z', shelf_letter_of("zero gravity"));
    CHECK_EQUAL('#', shelf_letter_of("1999"));
}

int main(void)
{
    CHECK_RUN(a_list_starts_on_its_selection_and_stays_inside, a_list_eases_to_its_selection,
              an_empty_list_has_nothing_to_select, preview_stops_where_the_queue_stops,
              preview_cannot_go_before_the_first_song, a_click_at_the_end_keeps_the_preview_open,
              preview_slides_back_after_4000_ms, seeking_speeds_up_the_longer_it_is_held,
              shelf_letters_come_from_the_first_letter);
}
