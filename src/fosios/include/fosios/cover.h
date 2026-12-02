#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/canvas.h"
#include "gfx/image.h"
#include "rings/ring.h"

typedef struct CoverArt {
    Image image;
    bool present;
    Color placeholder;
} CoverArt;

typedef struct RingStyle {
    int inner_radius;
    int bars;
    int length;
    int played_bars;
    const Ring *ring;
    Color played;
    Color unplayed;
    Color playhead;
} RingStyle;

Color cover_placeholder_color(uint32_t seed);
void cover_draw(Canvas *canvas, CoverArt art, Point centre, int radius, Color background);
void cover_ring_draw(Canvas *canvas, Point centre, RingStyle style);
