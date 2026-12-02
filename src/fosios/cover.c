#include "fosios/cover.h"

#include <stddef.h>

#include "fosios/draw.h"

enum {
    FULL_TURN = 36000,
    HOLE_RADIUS_DIVISOR = 25,
    RING_SHORTEST_PART = 6
};

static const Color PLACEHOLDER_COLORS[] = {
    COLOR_RGB(0xB9, 0x47, 0x2F), COLOR_RGB(0x2F, 0x4A, 0x5C), COLOR_RGB(0xD9, 0xB4, 0x4A),
    COLOR_RGB(0x5E, 0x6B, 0x3A), COLOR_RGB(0x7A, 0x4E, 0x8C), COLOR_RGB(0xA6, 0x7C, 0x52),
    COLOR_RGB(0x4F, 0x7C, 0x8A), COLOR_RGB(0x8C, 0x6A, 0x5D), COLOR_RGB(0x6A, 0x9A, 0x6F),
    COLOR_RGB(0x3D, 0x5A, 0x6C), COLOR_RGB(0x8E, 0x3B, 0x5B), COLOR_RGB(0xC4, 0x6A, 0x2B),
    COLOR_RGB(0x3E, 0x3A, 0x6E), COLOR_RGB(0x6E, 0x8A, 0x86), COLOR_RGB(0xA3, 0x3B, 0x32),
    COLOR_RGB(0x5A, 0x46, 0x36),
};

Color cover_placeholder_color(uint32_t seed)
{
    seed ^= seed >> 13;
    seed *= 0x5BD1E995u;
    seed ^= seed >> 15;
    return PLACEHOLDER_COLORS[seed % (sizeof PLACEHOLDER_COLORS / sizeof PLACEHOLDER_COLORS[0])];
}

static int half_width(int radius, int dy)
{
    int width = radius;
    while (width > 0 && width * width + dy * dy > radius * radius) {
        width--;
    }
    return width;
}

static Color sample(CoverArt art, int x, int y, int diameter)
{
    if (!art.present) {
        return art.placeholder;
    }
    int source_x = x * art.image.width / diameter;
    int source_y = y * art.image.height / diameter;
    return art.image.pixels[source_y * art.image.width + source_x];
}

static void draw_row(Canvas *canvas, CoverArt art, Point centre, int radius, int dy)
{
    int reach = half_width(radius, dy);
    int diameter = 2 * radius;
    Rect clip = canvas->clip;
    int y = centre.y + dy;
    if (y < clip.y || y >= clip.y + clip.height) {
        return;
    }
    for (int dx = -reach; dx < reach; dx++) {
        Color color = sample(art, dx + radius, dy + radius, diameter);
        canvas_fill_rect(canvas, (Rect){centre.x + dx, y, 1, 1}, color);
    }
}

void cover_draw(Canvas *canvas, CoverArt art, Point centre, int radius, Color background)
{
    for (int dy = -radius; dy < radius; dy++) {
        draw_row(canvas, art, centre, radius, dy);
    }
    int hole = radius / HOLE_RADIUS_DIVISOR + 2;
    draw_disc(canvas, centre, 2 * hole, background);
}

static int loudest_of(const Ring *ring)
{
    int loudest = 1;
    for (int bin = 0; ring != NULL && bin < RING_BINS; bin++) {
        if (ring_heard(ring, bin) && ring->bins[bin] > loudest) {
            loudest = ring->bins[bin];
        }
    }
    return loudest;
}

void cover_ring_draw(Canvas *canvas, Point centre, RingStyle style)
{
    DrawPolar inner = {centre.x, centre.y, style.inner_radius};
    int loudest = loudest_of(style.ring);
    int shortest = style.length / RING_SHORTEST_PART;
    for (int bar = 0; bar < style.bars; bar++) {
        int angle = (2 * bar + 1) * FULL_TURN / (2 * style.bars);
        Color color = bar < style.played_bars ? style.played : style.unplayed;
        int length = style.ring == NULL ? shortest : 0;
        int bin = bar * RING_BINS / style.bars;
        if (style.ring != NULL && ring_heard(style.ring, bin)) {
            length = shortest + (style.length - shortest) * style.ring->bins[bin] / loudest;
        }
        if (length == 0) {
            Point dot = draw_polar_point(inner, angle);
            canvas_fill_rect(canvas, (Rect){dot.x, dot.y, 1, 1}, style.unplayed);
            continue;
        }
        DrawPolar outer = {centre.x, centre.y, style.inner_radius + length};
        draw_line(canvas, draw_polar_point(inner, angle), draw_polar_point(outer, angle), color);
    }
    if (style.played_bars >= 0) {
        int angle = style.played_bars * FULL_TURN / style.bars;
        DrawPolar head = {centre.x, centre.y, style.inner_radius - 3};
        draw_disc(canvas, draw_polar_point(head, angle), 6, style.playhead);
    }
}
