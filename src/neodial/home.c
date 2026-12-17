#include "neodial/home.h"

#include "neodial/motion.h"

static void add(HomeSources *sources, HomeSource source, bool shown)
{
    if (shown) {
        sources->list[sources->count++] = source;
    }
}

HomeSources home_sources(bool playing, bool books, bool podcasts)
{
    HomeSources sources = {.count = 0};
    add(&sources, HOME_LIBRARY, true);
    add(&sources, HOME_SHELF, true);
    add(&sources, HOME_PLAYING, playing);
    add(&sources, HOME_RADIO, true);
    add(&sources, HOME_BOOKS, books);
    add(&sources, HOME_PODCASTS, podcasts);
    add(&sources, HOME_SETTINGS, true);
    return sources;
}

int home_index_of(const Home *home, HomeSource source)
{
    for (int index = 0; index < home->sources.count; index++) {
        if (home->sources.list[index] == source) {
            return index;
        }
    }
    return -1;
}

static HomeSource nearest_shown(const Home *home, HomeSource source)
{
    if (home_index_of(home, source) >= 0) {
        return source;
    }
    return source == HOME_PLAYING && home_index_of(home, HOME_RADIO) >= 0 ? HOME_RADIO : HOME_SHELF;
}

static int32_t resting_position(const Home *home)
{
    return home_index_of(home, home->selected) * MOTION_ONE + home->nudge * HOME_NUDGE;
}

int32_t home_distance(const Home *home, int32_t from, int32_t to)
{
    int32_t span = home->sources.count * MOTION_ONE;
    if (span <= 0) {
        return to - from;
    }
    int32_t away = (to - from) % span;
    if (away >= span / 2) {
        away -= span;
    } else if (away < -span / 2) {
        away += span;
    }
    return away;
}

void home_init(Home *home, HomeSources sources, HomeSource selected, uint32_t now_ms)
{
    *home = (Home){.sources = sources, .readout_since_ms = now_ms};
    home->selected = nearest_shown(home, selected);
    home->readout = home->selected;
    home->position = resting_position(home);
}

void home_set_sources(Home *home, HomeSources sources)
{
    int32_t offset =
        home_distance(home, home_index_of(home, home->selected) * MOTION_ONE, home->position);
    home->sources = sources;
    home->selected = nearest_shown(home, home->selected);
    home->readout = nearest_shown(home, home->readout);
    home->position = home_index_of(home, home->selected) * MOTION_ONE + offset;
}

void home_point_at(Home *home, HomeSource source, uint32_t now_ms)
{
    home->selected = nearest_shown(home, source);
    home->readout = home->selected;
    home->readout_since_ms = now_ms;
    home->nudge = 0;
    home->position = resting_position(home);
}

static void move_selection(Home *home, int direction)
{
    int count = home->sources.count;
    int index = (home_index_of(home, home->selected) + direction + count) % count;
    home->selected = home->sources.list[index];
}

void home_turn(Home *home, int direction, uint32_t now_ms)
{
    int step = direction > 0 ? 1 : -1;
    home->nudge += step;
    home->last_click_ms = now_ms;
    if (home->nudge >= HOME_CLICKS_PER_SOURCE || home->nudge <= -HOME_CLICKS_PER_SOURCE) {
        move_selection(home, home->nudge > 0 ? 1 : -1);
        home->nudge = 0;
    }
}

void home_update(Home *home, uint32_t now_ms, uint32_t fraction)
{
    uint32_t quiet = now_ms - home->last_click_ms;
    if (home->selected != home->readout && quiet > HOME_SETTLE_MS) {
        home->readout = home->selected;
        home->readout_since_ms = now_ms;
    }
    int32_t target = home->position + home_distance(home, home->position, resting_position(home));
    int32_t moved = motion_approach(home->position, target, fraction);
    home->position = resting_position(home) - home_distance(home, moved, resting_position(home));
}

uint8_t home_readout_alpha(const Home *home, uint32_t now_ms)
{
    if (home->selected != home->readout) {
        return HOME_DIMMED_ALPHA;
    }
    uint32_t shown = now_ms - home->readout_since_ms;
    return shown >= HOME_FADE_MS ? 255 : (uint8_t)(shown * 255 / HOME_FADE_MS);
}

HomeSource home_wake_source(bool playing)
{
    return playing ? HOME_PLAYING : HOME_RADIO;
}
