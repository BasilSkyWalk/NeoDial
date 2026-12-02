#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "fosios/cover.h"
#include "fosios/home.h"
#include "fosios/palette.h"
#include "fosios/playlists.h"
#include "fosios/tuner.h"
#include "gfx/canvas.h"

enum {
    HOME_TEXT_BYTES = 64,
    HOME_PLAYLIST_ROWS = 3,
    HOME_STRIP_ALBUMS = 104
};

typedef struct HomePlaying {
    bool playing;
    char title[HOME_TEXT_BYTES];
    char detail[HOME_TEXT_BYTES];
    char format[24];
    uint32_t position_ms;
    uint32_t duration_ms;
    CoverArt art;
} HomePlaying;

typedef struct HomeShelf {
    uint32_t albums;
    uint32_t current;
    char title[HOME_TEXT_BYTES];
    char detail[HOME_TEXT_BYTES];
    Color strip[HOME_STRIP_ALBUMS];
    CoverArt art;
} HomeShelf;

typedef struct HomePlaylists {
    uint32_t count;
    PlaylistRow rows[HOME_PLAYLIST_ROWS];
} HomePlaylists;

typedef struct HomeRadio {
    TunerBand band;
    int32_t position;
    bool on_air;
    char song[HOME_TEXT_BYTES];
} HomeRadio;

typedef struct HomeSpoken {
    bool present;
    uint32_t count;
    uint32_t in_progress;
    Color color;
    char title[HOME_TEXT_BYTES];
    char detail[HOME_TEXT_BYTES];
} HomeSpoken;

typedef struct HomeSettings {
    const char *bluetooth;
    const char *equalizer;
    const char *sleep_timer;
    char battery[16];
} HomeSettings;

typedef struct HomeView {
    const Palette *palette;
    char clock[8];
    int battery_percent;
    HomePlaying playing;
    HomeShelf shelf;
    HomePlaylists playlists;
    HomeRadio radio;
    HomeSpoken books;
    HomeSpoken podcasts;
    HomeSettings settings;
} HomeView;

const char *home_source_name(HomeSource source);
void home_view_draw(Canvas *canvas, const Home *home, const HomeView *view, uint32_t now_ms);
