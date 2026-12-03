#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "fosios/catalog.h"
#include "fosios/cover.h"
#include "fosios/motion.h"
#include "fosios/palette.h"
#include "gfx/canvas.h"

enum {
    NOW_PLAYING_LOOK_BACK = 2,
    NOW_PLAYING_LOOK_AHEAD = 5,
    NOW_PLAYING_AROUND = NOW_PLAYING_LOOK_BACK + 1 + NOW_PLAYING_LOOK_AHEAD,
    NOW_PLAYING_PREVIEW_MS = 4000,
    NOW_PLAYING_BUMP = MOTION_ONE / 6,
    NOW_PLAYING_SEEK_SLOW_MS = 1500,
    NOW_PLAYING_SEEK_FAST_MS = 3000
};

typedef struct NowPlayingTrack {
    bool valid;
    CatalogTrack track;
    CoverArt art;
} NowPlayingTrack;

typedef struct NowPlaying {
    int preview;
    int32_t preview_position;
    uint32_t preview_until_ms;
    int seeking;
    uint32_t seek_started_ms;
    NowPlayingTrack around[NOW_PLAYING_AROUND];
} NowPlaying;

typedef struct NowPlayingState {
    bool playing;
    uint32_t position_ms;
    uint32_t duration_ms;
    const char *context;
    const char *format;
    const Ring *ring;
} NowPlayingState;

typedef struct NowPlayingLook {
    const Palette *palette;
    int battery_percent;
    uint32_t now_ms;
    NowPlayingState state;
} NowPlayingLook;

void now_playing_open(NowPlaying *screen);
bool now_playing_turn(NowPlaying *screen, int direction, uint32_t now_ms);
void now_playing_update(NowPlaying *screen, uint32_t now_ms, uint32_t fraction);
bool now_playing_previewing(const NowPlaying *screen);
bool now_playing_animating(const NowPlaying *screen, uint32_t now_ms);
uint32_t now_playing_seek_rate(const NowPlaying *screen, uint32_t now_ms);
NowPlayingTrack *now_playing_track(NowPlaying *screen, int offset);
void now_playing_draw(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look);
