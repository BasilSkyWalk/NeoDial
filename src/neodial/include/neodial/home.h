#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    HOME_CLICKS_PER_SOURCE = 2,
    HOME_NUDGE = 300,

    HOME_SETTLE_MS = 220,
    HOME_FADE_MS = 180,
    HOME_DIMMED_ALPHA = 77
};

typedef enum HomeSource {
    HOME_LIBRARY,
    HOME_SHELF,
    HOME_PLAYING,
    HOME_RADIO,
    HOME_BOOKS,
    HOME_PODCASTS,
    HOME_SETTINGS,
    HOME_SOURCE_COUNT
} HomeSource;

typedef struct HomeSources {
    HomeSource list[HOME_SOURCE_COUNT];
    int count;
} HomeSources;

typedef struct Home {
    HomeSources sources;
    HomeSource selected;
    HomeSource readout;
    int nudge;
    uint32_t last_click_ms;
    uint32_t readout_since_ms;
    int32_t position;
} Home;

HomeSources home_sources(bool playing, bool books, bool podcasts);
void home_init(Home *home, HomeSources sources, HomeSource selected, uint32_t now_ms);
void home_set_sources(Home *home, HomeSources sources);
void home_point_at(Home *home, HomeSource source, uint32_t now_ms);
void home_turn(Home *home, int direction, uint32_t now_ms);
void home_update(Home *home, uint32_t now_ms, uint32_t fraction);
int home_index_of(const Home *home, HomeSource source);
int32_t home_distance(const Home *home, int32_t from, int32_t to);
uint8_t home_readout_alpha(const Home *home, uint32_t now_ms);
HomeSource home_wake_source(bool playing);
