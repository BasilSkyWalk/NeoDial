#include "fosios/draw.h"

#include <stdbool.h>

#include "gfx/text.h"
#include "ui/label.h"

enum {
    TRIG_ONE = 32767,
    TRIG_STEP = 50,
    TRIG_ENTRIES = 9000 / TRIG_STEP + 1,
    ARC_STEP = 20
};

static const char ELLIPSIS[] = "\xE2\x80\xA6";

static const int16_t SINE_TABLE[TRIG_ENTRIES] = {
    0,     286,   572,   858,   1144,  1429,  1715,  2000,  2286,  2571,  2856,  3141,  3425,
    3709,  3993,  4277,  4560,  4843,  5126,  5408,  5690,  5971,  6252,  6533,  6813,  7092,
    7371,  7649,  7927,  8204,  8481,  8757,  9032,  9306,  9580,  9853,  10126, 10397, 10668,
    10938, 11207, 11475, 11743, 12009, 12275, 12539, 12803, 13066, 13328, 13588, 13848, 14107,
    14364, 14621, 14876, 15130, 15383, 15635, 15886, 16135, 16383, 16631, 16876, 17121, 17364,
    17606, 17846, 18085, 18323, 18559, 18794, 19028, 19260, 19491, 19720, 19947, 20173, 20398,
    20621, 20842, 21062, 21280, 21497, 21712, 21925, 22137, 22347, 22555, 22762, 22967, 23170,
    23371, 23571, 23768, 23964, 24158, 24351, 24541, 24730, 24916, 25101, 25284, 25465, 25644,
    25821, 25996, 26169, 26340, 26509, 26676, 26841, 27004, 27165, 27324, 27481, 27635, 27788,
    27938, 28087, 28233, 28377, 28519, 28659, 28796, 28932, 29065, 29196, 29324, 29451, 29575,
    29697, 29817, 29934, 30049, 30162, 30273, 30381, 30487, 30591, 30692, 30791, 30888, 30982,
    31074, 31163, 31250, 31335, 31418, 31498, 31575, 31650, 31723, 31794, 31862, 31927, 31990,
    32051, 32109, 32165, 32218, 32269, 32318, 32364, 32407, 32448, 32487, 32523, 32556, 32587,
    32616, 32642, 32666, 32687, 32706, 32722, 32736, 32747, 32756, 32762, 32766, 32767,
};

static int quarter_sine(int centidegrees)
{
    int index = centidegrees / TRIG_STEP;
    int within = centidegrees % TRIG_STEP;
    if (index >= TRIG_ENTRIES - 1) {
        return SINE_TABLE[TRIG_ENTRIES - 1];
    }
    int low = SINE_TABLE[index];
    int high = SINE_TABLE[index + 1];
    return low + (high - low) * within / TRIG_STEP;
}

int draw_sin(int centidegrees)
{
    int angle = ((centidegrees % 36000) + 36000) % 36000;
    if (angle <= 9000) {
        return quarter_sine(angle);
    }
    if (angle <= 18000) {
        return quarter_sine(18000 - angle);
    }
    if (angle <= 27000) {
        return -quarter_sine(angle - 18000);
    }
    return -quarter_sine(36000 - angle);
}

int draw_cos(int centidegrees)
{
    return draw_sin(centidegrees + 9000);
}

Point draw_polar_point(DrawPolar polar, int centidegrees)
{
    int x = polar.cx + (polar.radius * draw_sin(centidegrees) + TRIG_ONE / 2) / TRIG_ONE;
    int y = polar.cy - (polar.radius * draw_cos(centidegrees) + TRIG_ONE / 2) / TRIG_ONE;
    return (Point){x, y};
}

static int start_x(const Font *font, DrawText style, Point baseline, const char *text)
{
    int width = text_width(font, text);
    if (style.max_width > 0 && width > style.max_width) {
        width = style.max_width;
    }
    if (style.align == DRAW_CENTER) {
        return baseline.x - width / 2;
    }
    return style.align == DRAW_RIGHT ? baseline.x - width : baseline.x;
}

void draw_text(Canvas *canvas, DrawText style, Point baseline, const char *text)
{
    TextStyle text_style = {.font = style.font, .color = style.color};
    Point pen = {start_x(style.font, style, baseline, text), baseline.y};
    if (style.max_width <= 0) {
        text_draw(canvas, text_style, pen, text);
        return;
    }
    LabelFit fit = label_fit(style.font, text, style.max_width);
    pen.x = text_draw_span(canvas, text_style, pen, (TextSpan){text, fit.byte_count});
    if (fit.ellipsis) {
        text_draw(canvas, text_style, pen, ELLIPSIS);
    }
}

static int magnitude(int value)
{
    return value < 0 ? -value : value;
}

static void plot(Canvas *canvas, int x, int y, Color color)
{
    canvas_fill_rect(canvas, (Rect){x, y, 1, 1}, color);
}

void draw_line(Canvas *canvas, Point from, Point to, Color color)
{
    int dx = magnitude(to.x - from.x);
    int dy = -magnitude(to.y - from.y);
    int step_x = from.x < to.x ? 1 : -1;
    int step_y = from.y < to.y ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        plot(canvas, from.x, from.y, color);
        if (from.x == to.x && from.y == to.y) {
            return;
        }
        int doubled = 2 * error;
        if (doubled >= dy) {
            error += dy;
            from.x += step_x;
        }
        if (doubled <= dx) {
            error += dx;
            from.y += step_y;
        }
    }
}

void draw_thick_line(Canvas *canvas, Point from, Point to, Color color)
{
    draw_line(canvas, from, to, color);
    bool steep = magnitude(to.y - from.y) > magnitude(to.x - from.x);
    Point shift = steep ? (Point){1, 0} : (Point){0, 1};
    draw_line(canvas, (Point){from.x + shift.x, from.y + shift.y},
              (Point){to.x + shift.x, to.y + shift.y}, color);
}

void draw_disc(Canvas *canvas, Point centre, int radius_halves, Color color)
{
    int reach = radius_halves / 2 + 1;
    int limit = radius_halves * radius_halves;
    for (int dy = -reach; dy <= reach; dy++) {
        for (int dx = -reach; dx <= reach; dx++) {
            if (4 * (dx * dx + dy * dy) <= limit) {
                plot(canvas, centre.x + dx, centre.y + dy, color);
            }
        }
    }
}

void draw_arc(Canvas *canvas, DrawPolar polar, int from_centidegrees, int to_centidegrees,
              Color color)
{
    for (int angle = from_centidegrees; angle <= to_centidegrees; angle += ARC_STEP) {
        Point point = draw_polar_point(polar, angle);
        plot(canvas, point.x, point.y, color);
    }
}

void draw_pointer_down(Canvas *canvas, Point tip, int half_width, Color color)
{
    int height = half_width + half_width / 3;
    for (int row = 0; row <= height; row++) {
        int reach = row * half_width / height;
        canvas_fill_rect(canvas, (Rect){tip.x - reach, tip.y - row, 2 * reach + 1, 1}, color);
    }
}

void draw_pointer_right(Canvas *canvas, Point tip, int half_height, Color color)
{
    for (int column = 0; column <= half_height; column++) {
        int reach = half_height - column;
        canvas_fill_rect(canvas, (Rect){tip.x - column, tip.y - reach, 1, 2 * reach + 1}, color);
    }
}

void draw_pill(Canvas *canvas, Rect area, Color color)
{
    int radius = area.height / 2;
    canvas_fill_rect(canvas, (Rect){area.x + radius, area.y, area.width - 2 * radius, area.height},
                     color);
    draw_disc(canvas, (Point){area.x + radius, area.y + radius}, 2 * radius, color);
    draw_disc(canvas, (Point){area.x + area.width - radius - 1, area.y + radius}, 2 * radius,
              color);
}

uint8_t draw_alpha(uint8_t alpha)
{
    return (uint8_t)((alpha * COLOR_ALPHA_OPAQUE + DRAW_OPAQUE / 2) / DRAW_OPAQUE);
}

Color draw_fade(Color background, Color color, uint8_t alpha)
{
    return color_blend(background, color, draw_alpha(alpha));
}
