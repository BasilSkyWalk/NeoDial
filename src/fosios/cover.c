#include "fosios/cover.h"

enum {
    PLAYHEAD_WIDTH = 2,
    PLAYHEAD_REACH = 3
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

void cover_draw(Canvas *canvas, CoverArt art, Point centre, int side)
{
    int left = centre.x - side / 2;
    int top = centre.y - side / 2;
    if (!art.present || art.image.width <= 0 || art.image.height <= 0) {
        canvas_fill_rect(canvas, (Rect){left, top, side, side}, art.placeholder);
        return;
    }
    image_draw_quad(canvas, art.image, (Quad){left, side, top, side, top, side});
}

void cover_progress_draw(Canvas *canvas, Rect area, uint32_t position, uint32_t length,
                         ProgressStyle style)
{
    int played = 0;
    if (length > 0) {
        uint32_t reached = position < length ? position : length;
        played = (int)((uint64_t)reached * (uint32_t)area.width / length);
    }
    canvas_fill_rect(canvas, (Rect){area.x, area.y, played, area.height}, style.played);
    canvas_fill_rect(canvas, (Rect){area.x + played, area.y, area.width - played, area.height},
                     style.unplayed);
    int head = area.x + played - PLAYHEAD_WIDTH / 2;
    head = head < area.x ? area.x : head;
    head =
        head > area.x + area.width - PLAYHEAD_WIDTH ? area.x + area.width - PLAYHEAD_WIDTH : head;
    Rect mark = {head, area.y - PLAYHEAD_REACH, PLAYHEAD_WIDTH, area.height + 2 * PLAYHEAD_REACH};
    canvas_fill_rect(canvas, mark, style.playhead);
}
