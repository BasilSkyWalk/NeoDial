#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/canvas.h"
#include "neodial/catalog.h"
#include "neodial/cover.h"
#include "neodial/dial.h"
#include "neodial/palette.h"

enum {
    NOW_PLAYING_REACH = 2,
    NOW_PLAYING_WINDOW = 2 * NOW_PLAYING_REACH + 1
};

typedef struct NowPlayingEntry {
    bool valid;
    uint8_t number;
    CatalogTrack track;
    CoverArt art;
} NowPlayingEntry;

typedef struct NowPlaying {
    Dial dial;
    NowPlayingEntry now;
    NowPlayingEntry window[NOW_PLAYING_WINDOW];
    int centre;
} NowPlaying;

typedef struct NowPlayingState {
    bool playing;
    bool station;
    bool single_album;
    bool favourite;
    DialMode mode;
    int earlier;
    int later;
    uint32_t position_ms;
    uint32_t duration_ms;
    const char *context;
    const char *format;
} NowPlayingState;

typedef struct NowPlayingLook {
    const Palette *palette;
    int battery_percent;
    uint32_t now_ms;
    NowPlayingState state;
} NowPlayingLook;

void now_playing_open(NowPlaying *screen);
NowPlayingEntry *now_playing_entry(NowPlaying *screen, int offset);
bool now_playing_sliding(const NowPlaying *screen, bool single_album);
void now_playing_draw(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look);
