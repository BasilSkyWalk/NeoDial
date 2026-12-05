#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    DIAL_STOPS = 5,
    DIAL_IDLE_MS = 2000,
    DIAL_VOLUME_MS = 1200,
    DIAL_SEEK_TICKS = 24,
    DIAL_SEEK_MAX_MS = 30000,
    DIAL_SEEK_MIN_MS = 1000,
    DIAL_FAST_STEPS = 3,
    DIAL_TAIL_MS = 1000,
    DIAL_STATION_AHEAD = 5,
    DIAL_SETTLE_MS = 500,
    DIAL_GRAB_IDLE_MS = 3000,
    DIAL_QUEUE_IDLE_MS = 6000,
    DIAL_RELEASE_FADE_MS = 1000,
    DIAL_RELEASE_ALPHA = 102
};

typedef enum DialStop {
    DIAL_STOP_PLAY,
    DIAL_STOP_POSITION,
    DIAL_STOP_QUEUE,
    DIAL_STOP_MODE,
    DIAL_STOP_FAVOURITE
} DialStop;

typedef enum DialGrab {
    DIAL_FREE,
    DIAL_GRAB_POSITION,
    DIAL_GRAB_QUEUE,
    DIAL_GRAB_MODE
} DialGrab;

typedef enum DialMode {
    DIAL_MODE_OFF,
    DIAL_MODE_SHUFFLE_SONGS,
    DIAL_MODE_SHUFFLE_ALBUMS,
    DIAL_MODE_REPEAT_ALL,
    DIAL_MODE_REPEAT_ONE,
    DIAL_MODES
} DialMode;

typedef enum DialEffect {
    DIAL_NOTHING,
    DIAL_PAUSE,
    DIAL_SEEK,
    DIAL_PLAY_NOW,
    DIAL_SET_MODE,
    DIAL_FAVOURITE,
    DIAL_NOT_ON_STATION
} DialEffect;

typedef struct DialContext {
    uint32_t now_ms;
    bool station;
    bool single_album;
    int track;
    uint32_t position_ms;
    uint32_t duration_ms;
    DialMode mode;
    int earlier;
    int later;
} DialContext;

typedef struct DialResult {
    DialEffect effect;
    int queue_offset;
    uint32_t position_ms;
    DialMode mode;
} DialResult;

typedef struct Dial {
    bool up;
    bool volume_only;
    uint32_t touched_ms;
    uint32_t volume_until_ms;
    int volume;
    int32_t volume_shown;
    int32_t rise;
    int stop;
    int32_t stop_shown;
    DialGrab grab;
    int grab_track;
    int marker;
    int marker_low;
    int marker_high;
    int32_t marker_shown;
    uint32_t marker_start_ms;
    uint32_t step_ms;
    uint32_t last_ms;
    int queue;
    int32_t queue_shown;
    int mode;
    int32_t mode_shown;
    int mode_count;
    DialMode modes[DIAL_MODES];
    int applied;
} Dial;

void dial_init(Dial *dial);
DialStop dial_stop(const Dial *dial);
int dial_modes(bool single_album, DialMode current, DialMode *modes);
DialMode dial_mode_of(unsigned shuffle, unsigned repeat);
uint32_t dial_marker_ms(const Dial *dial, int marker);
bool dial_showing_volume(const Dial *dial, uint32_t now_ms);
bool dial_waiting(const Dial *dial);
uint8_t dial_release_alpha(const Dial *dial, uint32_t now_ms);
void dial_turn(Dial *dial, int direction, bool fast, const DialContext *context);
DialResult dial_ok(Dial *dial, const DialContext *context);
void dial_let_go(Dial *dial, uint32_t now_ms);
void dial_drop(Dial *dial);
void dial_show_volume(Dial *dial, int volume, uint32_t now_ms);
void dial_hide_volume(Dial *dial, uint32_t now_ms);
DialResult dial_update(Dial *dial, const DialContext *context, uint32_t fraction);
bool dial_animating(const Dial *dial, uint32_t now_ms);
