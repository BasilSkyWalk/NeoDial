#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    MOTION_ONE = 1000,
    MOTION_SNAP = 2,
    MOTION_EASE_RATE = 16,
    MOTION_FRACTION_ONE = 65536,
    MOTION_SLIDE_MS = 240
};

typedef struct Slide {
    bool active;
    int direction;
    uint32_t started_ms;
} Slide;

uint32_t motion_ease_fraction(uint32_t elapsed_ms, bool reduced);
int32_t motion_approach(int32_t position, int32_t target, uint32_t fraction);
void slide_start(Slide *slide, int direction, uint32_t now_ms, bool reduced);
int slide_offset(Slide *slide, int width, uint32_t now_ms);
