#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/canvas.h"
#include "gfx/image.h"

typedef struct CoverArt {
    Image image;
    bool present;
    Color placeholder;
} CoverArt;

typedef struct ProgressStyle {
    Color played;
    Color unplayed;
    Color playhead;
} ProgressStyle;

Color cover_placeholder_color(uint32_t seed);
void cover_draw(Canvas *canvas, CoverArt art, Point centre, int side);
void cover_draw_smooth(Canvas *canvas, CoverArt art, Point centre, int side);
void cover_draw_quad_smooth(Canvas *canvas, Image image, Quad quad, QuadLight light, uint8_t sheen);
void cover_progress_draw(Canvas *canvas, Rect area, uint32_t position, uint32_t length,
                         ProgressStyle style);
