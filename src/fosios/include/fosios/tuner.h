#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "fosios/cover.h"
#include "fosios/palette.h"
#include "gfx/canvas.h"
#include "radio/stations.h"

enum {
    TUNER_REST_MS = 250,
    TUNER_TEXT_BYTES = 64,
    TUNER_ON_AIR = 850,
    TUNER_NAMED = 500,
    TUNER_STATIC = 350,
    TUNER_NO_STATION = -1
};

typedef struct TunerBand {
    const Stations *stations;
    const int *list;
    int count;
} TunerBand;

typedef struct Tuner {
    int32_t target;
    int32_t shown;
    int stations;
    int locked;
    int resting;
    uint32_t rest_since_ms;
} Tuner;

typedef struct TunerSong {
    bool valid;
    int station;
    char title[TUNER_TEXT_BYTES];
    char artist[TUNER_TEXT_BYTES];
    uint32_t offset_ms;
    uint32_t duration_ms;
    uint16_t art_album;
    uint16_t track;
    CoverArt art;
    Ring ring;
} TunerSong;

typedef struct TunerLook {
    const Palette *palette;
    int battery_percent;
    uint32_t now_ms;
    TunerBand band;
    const TunerSong *song;
} TunerLook;

void tuner_open(Tuner *tuner, int stations, int station);
void tuner_turn(Tuner *tuner, int direction, uint32_t now_ms);
void tuner_update(Tuner *tuner, uint32_t now_ms, uint32_t fraction);
bool tuner_snap(Tuner *tuner, uint32_t now_ms);
int tuner_ready(const Tuner *tuner, uint32_t now_ms);
int tuner_nearest(const Tuner *tuner);
uint32_t tuner_clarity(const Tuner *tuner);
uint32_t tuner_target_clarity(const Tuner *tuner);
bool tuner_animating(const Tuner *tuner);
void tuner_describe(const Station *station, char *buffer, uint32_t capacity);
void tuner_draw(Canvas *canvas, const Tuner *tuner, TunerLook look);
