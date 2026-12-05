#include "neodial/now_playing.h"

#include <stddef.h>

#include "core/string_builder.h"
#include "neodial/chrome.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/motion.h"

enum {
    SCREEN_WIDTH = 240,
    SCREEN_HEIGHT = 320,
    CENTRE_X = 120,
    COVER_Y = 117,
    COVER_SIDE = 174,
    NEIGHBOUR_SIDE = 104,
    SLIDE_PIXELS = 150,
    BAR_LEFT = 14,
    BAR_WIDTH = 212,
    BAR_Y = 221,
    BAR_HEIGHT = 3,
    TEXT_WIDTH = 222,
    TITLE_Y = 268,
    DETAIL_Y = 285,
    TIMES_Y = 310,
    PANEL_Y = 234,
    ARC_TRAVEL = 92,
    ARC_CY = 672,
    ARC_RADIUS = 400,
    ICON_RADIUS = 378,
    LABEL_RADIUS = 376,
    POINTER_Y = 269,
    POINTER_HALF = 5,
    NAME_Y = 253,
    NAME_WIDTH = 222,
    HINT_Y = 316,
    ARC_REACH = 2400,
    STOP_SPACING = 900,
    MINOR_SPACING = 300,
    VOLUME_SPACING = 300,
    POSITION_SPACING = 320,
    MODE_SPACING = 1200,
    QUEUE_SPACING = 900,
    ICON_BIG = 18,
    ICON_SMALL = 13,
    QUEUE_BIG = 18,
    QUEUE_SMALL = 12,
    FADE_START = 357,
    FADE_SPAN = 90,
    DISABLED_PERCENT = 35,
    VOLUME_MOST = 50,
    LINE_BYTES = CATALOG_TEXT_BYTES + 40
};

typedef enum Icon {
    ICON_PLAY,
    ICON_PAUSE,
    ICON_POSITION,
    ICON_QUEUE,
    ICON_HEART,
    ICON_HEART_FULL,
    ICON_MODE
} Icon;

typedef struct Arc {
    Canvas *canvas;
    DrawPolar circle;
    const Palette *palette;
    uint8_t alpha;
} Arc;

static const char *const MODE_NAMES[DIAL_MODES] = {"OFF", "SHUFFLE SONGS", "SHUFFLE ALBUMS",
                                                   "REPEAT ALL", "REPEAT ONE"};
static const char DOT[] = " \xC2\xB7 ";

void now_playing_open(NowPlaying *screen)
{
    dial_drop(&screen->dial);
    screen->dial.rise = 0;
    screen->dial.stop_shown = screen->dial.stop * MOTION_ONE;
    screen->dial.queue = 0;
    screen->dial.queue_shown = 0;
}

NowPlayingEntry *now_playing_entry(NowPlaying *screen, int offset)
{
    int slot = offset - screen->centre + NOW_PLAYING_REACH;
    return slot >= 0 && slot < NOW_PLAYING_WINDOW ? &screen->window[slot] : NULL;
}

static const NowPlayingEntry *entry_at(const NowPlaying *screen, int offset)
{
    int slot = offset - screen->centre + NOW_PLAYING_REACH;
    return slot >= 0 && slot < NOW_PLAYING_WINDOW && screen->window[slot].valid
               ? &screen->window[slot]
               : NULL;
}

bool now_playing_sliding(const NowPlaying *screen, bool single_album)
{
    const Dial *dial = &screen->dial;
    return !single_album && (dial->grab == DIAL_GRAB_QUEUE || dial->queue_shown != 0);
}

static int magnitude(int value)
{
    return value < 0 ? -value : value;
}

static int angle_of(int index, int32_t shown, int spacing)
{
    return (int)(((int64_t)index * MOTION_ONE - shown) * spacing / MOTION_ONE);
}

static Point at_radius(const Arc *arc, int radius, int angle)
{
    DrawPolar polar = arc->circle;
    polar.radius = radius;
    return draw_polar_point(polar, angle);
}

static Color faded(const Arc *arc, Color color, int angle)
{
    int away = magnitude(at_radius(arc, ARC_RADIUS, angle).x - CENTRE_X);
    int alpha = FADE_START - away * DRAW_OPAQUE / FADE_SPAN;
    alpha = alpha < 0 ? 0 : (alpha > DRAW_OPAQUE ? DRAW_OPAQUE : alpha);
    alpha = alpha * arc->alpha / 255;
    return draw_fade(arc->palette->bg, color, (uint8_t)alpha);
}

static int closeness(int angle, int spacing)
{
    int away = magnitude(angle);
    return away >= spacing ? 0 : spacing - away;
}

static void tick(const Arc *arc, int angle, int length, Color color)
{
    draw_line(arc->canvas, at_radius(arc, ARC_RADIUS, angle),
              at_radius(arc, ARC_RADIUS - length, angle), faded(arc, color, angle));
}

static void label(const Arc *arc, int angle, Color color, const char *text)
{
    Point point = at_radius(arc, LABEL_RADIUS, angle);
    DrawText style = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = faded(arc, color, angle), .align = DRAW_CENTER};
    draw_text(arc->canvas, style, (Point){point.x, point.y + 4}, text);
}

static void draw_heart(Canvas *canvas, Point centre, int side, Color color)
{
    int quarter = side / 4;
    int lobe = side * 3 / 5;
    draw_disc(canvas, (Point){centre.x - quarter, centre.y - side / 6}, lobe, color);
    draw_disc(canvas, (Point){centre.x + quarter, centre.y - side / 6}, lobe, color);
    draw_pointer_down(canvas, (Point){centre.x, centre.y + side / 2}, side / 2, color);
}

static void draw_repeat(Canvas *canvas, Point centre, int side, Color color)
{
    int radius = side / 3;
    draw_arc(canvas, (DrawPolar){centre.x, centre.y, radius}, 4500, 33000, color);
    draw_arc(canvas, (DrawPolar){centre.x, centre.y, radius - 1}, 4500, 33000, color);
    draw_pointer_right(canvas, (Point){centre.x + 3, centre.y - radius}, 2, color);
}

static void draw_shuffle(Canvas *canvas, Point centre, int side, Color color)
{
    int half = side / 2;
    int third = side / 3;
    draw_thick_line(canvas, (Point){centre.x - half, centre.y + third},
                    (Point){centre.x + half - 2, centre.y - third}, color);
    draw_thick_line(canvas, (Point){centre.x - half, centre.y - third},
                    (Point){centre.x + half - 2, centre.y + third}, color);
    draw_pointer_right(canvas, (Point){centre.x + half, centre.y - third}, 2, color);
    draw_pointer_right(canvas, (Point){centre.x + half, centre.y + third}, 2, color);
}

static void draw_mode_icon(Canvas *canvas, DialMode mode, Point centre, int side, Color color)
{
    int half = side / 2;
    switch (mode) {
    case DIAL_MODE_OFF:
        canvas_fill_rect(canvas, (Rect){centre.x - half, centre.y - 1, side - 3, 2}, color);
        draw_pointer_right(canvas, (Point){centre.x + half, centre.y}, side / 4, color);
        return;
    case DIAL_MODE_SHUFFLE_SONGS:
        draw_shuffle(canvas, centre, side, color);
        return;
    case DIAL_MODE_SHUFFLE_ALBUMS:
        draw_shuffle(canvas, centre, side, color);
        canvas_fill_rect(canvas,
                         (Rect){centre.x - side / 8, centre.y + side / 3 + 2, side / 4, side / 4},
                         color);
        return;
    case DIAL_MODE_REPEAT_ALL:
        draw_repeat(canvas, centre, side, color);
        return;
    case DIAL_MODE_REPEAT_ONE:
        draw_repeat(canvas, centre, side, color);
        canvas_fill_rect(canvas, (Rect){centre.x, centre.y - side / 6, 1, side / 3 + 1}, color);
        return;
    case DIAL_MODES:
        return;
    }
}

static void draw_icon(Canvas *canvas, Icon icon, Point centre, int side, Color color, Color bg)
{
    int half = side / 2;
    int third = side / 3;
    switch (icon) {
    case ICON_PLAY:
        draw_pointer_right(canvas, (Point){centre.x + side / 4, centre.y}, half, color);
        return;
    case ICON_PAUSE: {
        int width = side / 4 < 2 ? 2 : side / 4;
        int height = side * 3 / 4;
        canvas_fill_rect(canvas,
                         (Rect){centre.x - width - width / 2, centre.y - height / 2, width, height},
                         color);
        canvas_fill_rect(canvas, (Rect){centre.x + width / 2, centre.y - height / 2, width, height},
                         color);
        return;
    }
    case ICON_POSITION:
        canvas_fill_rect(canvas, (Rect){centre.x - half, centre.y, side, 2}, color);
        canvas_fill_rect(canvas, (Rect){centre.x - 3, centre.y - third, 2, 2 * third + 1}, color);
        return;
    case ICON_QUEUE:
        for (int row = -1; row <= 1; row++) {
            int y = centre.y + row * third;
            canvas_fill_rect(canvas, (Rect){centre.x - half, y - 1, 2, 2}, color);
            canvas_fill_rect(canvas, (Rect){centre.x - half + 4, y - 1, side - 4, 2}, color);
        }
        return;
    case ICON_HEART:
        draw_heart(canvas, centre, side, color);
        draw_heart(canvas, (Point){centre.x, centre.y - 1}, side - 5, bg);
        return;
    case ICON_HEART_FULL:
        draw_heart(canvas, centre, side, color);
        return;
    case ICON_MODE:
        return;
    }
}

static int icon_side(int angle, int spacing)
{
    return ICON_SMALL + (ICON_BIG - ICON_SMALL) * closeness(angle, spacing) / spacing;
}

static Color pick(const Arc *arc, int angle, int spacing)
{
    return magnitude(angle) < spacing / 2 ? arc->palette->ink : arc->palette->mute;
}

static int floor_units(int32_t shown)
{
    return (shown >= 0 ? shown + MOTION_ONE / 2 : shown - MOTION_ONE / 2) / MOTION_ONE;
}

static void draw_stop_ticks(const Arc *arc, int32_t shown)
{
    int travel = (int)((int64_t)shown * STOP_SPACING / MOTION_ONE);
    int phase = ((travel % MINOR_SPACING) + MINOR_SPACING) % MINOR_SPACING;
    for (int angle = -phase - 3 * STOP_SPACING; angle <= ARC_REACH; angle += MINOR_SPACING) {
        if (angle < -ARC_REACH) {
            continue;
        }
        bool major = ((angle + travel) % STOP_SPACING + STOP_SPACING) % STOP_SPACING == 0;
        tick(arc, angle, major ? 6 : 3, major ? arc->palette->mute : arc->palette->faint);
    }
}

static void draw_stops(const Arc *arc, const Dial *dial, NowPlayingState state)
{
    draw_stop_ticks(arc, dial->stop_shown);
    int nearest = floor_units(dial->stop_shown);
    for (int index = nearest - 3; index <= nearest + 3; index++) {
        int angle = angle_of(index, dial->stop_shown, STOP_SPACING);
        if (magnitude(angle) > ARC_REACH) {
            continue;
        }
        int stop = ((index % DIAL_STOPS) + DIAL_STOPS) % DIAL_STOPS;
        Color color = faded(arc, pick(arc, angle, STOP_SPACING), angle);
        if (stop == DIAL_STOP_MODE && state.station) {
            color = draw_fade(arc->palette->bg, color, DRAW_OPAQUE * DISABLED_PERCENT / 100);
        }
        Point centre = at_radius(arc, ICON_RADIUS, angle);
        int side = icon_side(angle, STOP_SPACING);
        static const Icon ICONS[DIAL_STOPS] = {ICON_PLAY, ICON_POSITION, ICON_QUEUE, ICON_MODE,
                                               ICON_HEART};
        Icon icon = ICONS[stop];
        if (stop == DIAL_STOP_PLAY && state.playing) {
            icon = ICON_PAUSE;
        } else if (stop == DIAL_STOP_FAVOURITE && state.favourite) {
            icon = ICON_HEART_FULL;
        }
        if (icon == ICON_MODE) {
            draw_mode_icon(arc->canvas, state.mode, centre, side, color);
        } else {
            draw_icon(arc->canvas, icon, centre, side, color, arc->palette->bg);
        }
    }
}

static void draw_volume(const Arc *arc, const Dial *dial)
{
    int nearest = floor_units(dial->volume_shown);
    for (int step = nearest - 9; step <= nearest + 9; step++) {
        int angle = angle_of(step, dial->volume_shown, VOLUME_SPACING);
        if (step < -1 || step > VOLUME_MOST + 1 || magnitude(angle) > ARC_REACH) {
            continue;
        }
        if (step < 0 || step > VOLUME_MOST) {
            tick(arc, angle, 12, arc->palette->ink);
            continue;
        }
        Color color = step <= dial->volume ? arc->palette->ink : arc->palette->mute;
        tick(arc, angle, step % 5 == 0 ? 9 : 5, color);
        if (step % 10 == 0) {
            char number[4];
            StringBuilder builder = string_builder_make(number, sizeof number);
            string_builder_append_unsigned(&builder, (uint32_t)step);
            label(arc, angle, arc->palette->mute, number);
        }
    }
}

static void draw_position(const Arc *arc, const Dial *dial, NowPlayingState state)
{
    int nearest = floor_units(dial->marker_shown);
    int first = nearest - 8 < dial->marker_low ? dial->marker_low : nearest - 8;
    int last = nearest + 8 > dial->marker_high ? dial->marker_high : nearest + 8;
    for (int step = first; step <= last; step++) {
        int angle = angle_of(step, dial->marker_shown, POSITION_SPACING);
        if (magnitude(angle) > ARC_REACH) {
            continue;
        }
        Color color = step == 0 ? arc->palette->acc : arc->palette->mute;
        if (step == dial->marker_low || step == dial->marker_high) {
            tick(arc, angle, 13, arc->palette->ink);
        } else if (step % 3 == 0) {
            tick(arc, angle, 9, color);
            char time[12];
            chrome_minutes_seconds(time, dial_marker_ms(dial, step));
            label(arc, angle, arc->palette->mute, time);
        } else {
            tick(arc, angle, 5, color);
        }
    }
    int64_t playing = ((int64_t)state.position_ms - dial->marker_start_ms) * MOTION_ONE /
                      (dial->step_ms > 0 ? dial->step_ms : 1);
    int angle = (int)((playing - dial->marker_shown) * POSITION_SPACING / MOTION_ONE);
    if (magnitude(angle) <= ARC_REACH) {
        draw_disc(arc->canvas, at_radius(arc, ARC_RADIUS, angle), 5, arc->palette->ink);
    }
}

static void draw_queue(const Arc *arc, const NowPlaying *screen, NowPlayingState state)
{
    const Dial *dial = &screen->dial;
    for (int offset = screen->centre - NOW_PLAYING_REACH;
         offset <= screen->centre + NOW_PLAYING_REACH; offset++) {
        const NowPlayingEntry *entry = entry_at(screen, offset);
        int angle = angle_of(offset, dial->queue_shown, QUEUE_SPACING);
        if (entry == NULL || magnitude(angle) > ARC_REACH) {
            continue;
        }
        if (state.single_album) {
            char number[4] = {(char)('0' + entry->number / 10 % 10),
                              (char)('0' + entry->number % 10), '\0', '\0'};
            label(arc, angle, offset == dial->queue ? arc->palette->ink : arc->palette->mute,
                  number);
            continue;
        }
        int side = QUEUE_SMALL +
                   (QUEUE_BIG - QUEUE_SMALL) * closeness(angle, QUEUE_SPACING) / QUEUE_SPACING;
        cover_draw(arc->canvas, entry->art, at_radius(arc, ICON_RADIUS, angle), side);
    }
}

static void draw_modes(const Arc *arc, const Dial *dial)
{
    for (int index = 0; index < dial->mode_count; index++) {
        int angle = angle_of(index, dial->mode_shown, MODE_SPACING);
        if (magnitude(angle) <= ARC_REACH) {
            draw_mode_icon(arc->canvas, dial->modes[index], at_radius(arc, ICON_RADIUS, angle),
                           icon_side(angle, MODE_SPACING),
                           faded(arc, pick(arc, angle, MODE_SPACING), angle));
        }
    }
}

static void append_upper(StringBuilder *builder, const char *text)
{
    for (const char *letter = text; *letter != '\0'; letter++) {
        char value = *letter;
        string_builder_append_char(builder,
                                   value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
    }
}

static const char *queue_line(const NowPlaying *screen, StringBuilder *builder)
{
    int offset = screen->dial.queue;
    const NowPlayingEntry *entry = entry_at(screen, offset);
    if (offset == 0 || entry == NULL) {
        string_builder_append(builder, "QUEUE \xC2\xB7 PLAYING NOW");
        return "TURN TO PICK A SONG";
    }
    string_builder_append(builder, offset > 0 ? "NEXT " : "EARLIER ");
    string_builder_append_unsigned(builder, (uint32_t)magnitude(offset));
    string_builder_append(builder, DOT);
    append_upper(builder, entry->track.title);
    return "OK PLAYS IT";
}

static const char *position_line(const Dial *dial, NowPlayingState state, StringBuilder *builder)
{
    char time[12];
    uint32_t marker = dial_marker_ms(dial, dial->marker);
    chrome_minutes_seconds(time, marker);
    string_builder_append(builder, "POSITION");
    string_builder_append(builder, DOT);
    string_builder_append(builder, time);
    if (!dial_waiting(dial)) {
        return "";
    }
    string_builder_append(builder, DOT);
    bool ahead = marker >= state.position_ms;
    chrome_minutes_seconds(time, ahead ? marker - state.position_ms : state.position_ms - marker);
    string_builder_append_char(builder, ahead ? '+' : '-');
    string_builder_append(builder, time);
    return "STOP TURNING TO JUMP";
}

static const char *free_line(const NowPlaying *screen, NowPlayingState state,
                             StringBuilder *builder)
{
    switch (dial_stop(&screen->dial)) {
    case DIAL_STOP_PLAY:
        string_builder_append(builder, state.playing ? "PLAYING" : "PAUSED");
        return "";
    case DIAL_STOP_POSITION:
        string_builder_append(builder, "POSITION");
        return "";
    case DIAL_STOP_QUEUE:
        string_builder_append(builder, "QUEUE");
        return "";
    case DIAL_STOP_MODE:
        string_builder_append(builder, "SHUFFLE / REPEAT");
        if (state.station) {
            return "NOT ON A RADIO STATION";
        }
        string_builder_append(builder, DOT);
        string_builder_append(builder, MODE_NAMES[state.mode]);
        return "";
    case DIAL_STOP_FAVOURITE:
        string_builder_append(builder, state.favourite ? "FAVOURITE \xC2\xB7 ON" : "FAVOURITE");
        return "";
    }
    return "";
}

static const char *grabbed_line(const NowPlaying *screen, NowPlayingState state,
                                StringBuilder *builder)
{
    const Dial *dial = &screen->dial;
    switch (dial->grab) {
    case DIAL_FREE:
        return free_line(screen, state, builder);
    case DIAL_GRAB_POSITION:
        return position_line(dial, state, builder);
    case DIAL_GRAB_QUEUE:
        return queue_line(screen, builder);
    case DIAL_GRAB_MODE:
        string_builder_append(builder, "SHUFFLE / REPEAT");
        string_builder_append(builder, DOT);
        string_builder_append(builder, MODE_NAMES[dial->modes[dial->mode]]);
        return dial_waiting(dial) ? "STOP TURNING TO SET IT" : "SET";
    }
    return "";
}

static void draw_lines(const Arc *arc, const NowPlaying *screen, NowPlayingLook look, int dy)
{
    char name[LINE_BYTES];
    StringBuilder builder = string_builder_make(name, sizeof name);
    const char *hint = grabbed_line(screen, look.state, &builder);
    if (dial_showing_volume(&screen->dial, look.now_ms)) {
        builder = string_builder_make(name, sizeof name);
        string_builder_append(&builder, "VOLUME");
        string_builder_append(&builder, DOT);
        string_builder_append_unsigned(&builder, (uint32_t)screen->dial.volume);
        if (screen->dial.grab == DIAL_FREE) {
            hint = "";
        }
    }
    const Dial *dial = &screen->dial;
    bool paused = !look.state.playing && dial->grab == DIAL_FREE &&
                  dial_stop(dial) == DIAL_STOP_PLAY && !dial_showing_volume(dial, look.now_ms);
    DrawText style = {.font = &FONT_NEODIAL_REGULAR_11,
                      .color = paused ? arc->palette->acc : arc->palette->ink,
                      .align = DRAW_CENTER,
                      .max_width = NAME_WIDTH};
    draw_text(arc->canvas, style, (Point){CENTRE_X, NAME_Y + dy}, name);
    bool set = screen->dial.grab == DIAL_GRAB_MODE && !dial_waiting(&screen->dial);
    style.color =
        draw_fade(arc->palette->bg, set ? arc->palette->acc : arc->palette->mute, arc->alpha);
    style.max_width = TEXT_WIDTH;
    draw_text(arc->canvas, style, (Point){CENTRE_X, HINT_Y + dy}, hint);
}

static void draw_dial(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    const Dial *dial = &screen->dial;
    int dy = (int)((int64_t)(MOTION_ONE - dial->rise) * ARC_TRAVEL / MOTION_ONE);
    canvas_fill_rect(canvas, (Rect){0, PANEL_Y + dy, SCREEN_WIDTH, SCREEN_HEIGHT},
                     look.palette->bg);
    Arc arc = {canvas,
               {CENTRE_X, ARC_CY + dy, ARC_RADIUS},
               look.palette,
               dial_release_alpha(dial, look.now_ms)};
    draw_arc(canvas, arc.circle, -ARC_REACH, ARC_REACH, look.palette->faint);
    if (dial->grab == DIAL_FREE && dial_showing_volume(dial, look.now_ms)) {
        draw_volume(&arc, dial);
    } else if (dial->grab == DIAL_GRAB_POSITION) {
        draw_position(&arc, dial, look.state);
    } else if (dial->grab == DIAL_GRAB_QUEUE) {
        draw_queue(&arc, screen, look.state);
    } else if (dial->grab == DIAL_GRAB_MODE) {
        draw_modes(&arc, dial);
    } else {
        draw_stops(&arc, dial, look.state);
    }
    draw_pointer_down(canvas, (Point){CENTRE_X, POINTER_Y + dy}, POINTER_HALF, look.palette->acc);
    draw_lines(&arc, screen, look, dy);
}

static void draw_covers(Canvas *canvas, const NowPlaying *screen, NowPlayingState state)
{
    if (!now_playing_sliding(screen, state.single_album)) {
        cover_draw_smooth(canvas, screen->now.art, (Point){CENTRE_X, COVER_Y}, COVER_SIDE);
        return;
    }
    int32_t shown = screen->dial.queue_shown;
    for (int pass = 0; pass < 2; pass++) {
        for (int offset = screen->centre - NOW_PLAYING_REACH;
             offset <= screen->centre + NOW_PLAYING_REACH; offset++) {
            const NowPlayingEntry *entry = entry_at(screen, offset);
            int32_t away = offset * MOTION_ONE - shown;
            int32_t distance = away < 0 ? -away : away;
            bool near = distance < MOTION_ONE / 2;
            if (entry == NULL || distance > 2 * MOTION_ONE || near != (pass == 1)) {
                continue;
            }
            int32_t shrink = distance > MOTION_ONE ? MOTION_ONE : distance;
            int side = COVER_SIDE - (int)((COVER_SIDE - NEIGHBOUR_SIDE) * shrink / MOTION_ONE);
            int x = CENTRE_X + (int)(away * SLIDE_PIXELS / MOTION_ONE);
            cover_draw_smooth(canvas, entry->art, (Point){x, COVER_Y}, side);
        }
    }
}

static int bar_x(uint32_t position, uint32_t duration)
{
    uint32_t reached = position < duration ? position : duration;
    return BAR_LEFT + (duration > 0 ? (int)((uint64_t)reached * BAR_WIDTH / duration) : 0);
}

static void draw_progress(Canvas *canvas, const Dial *dial, NowPlayingLook look)
{
    const Palette *palette = look.palette;
    int played = bar_x(look.state.position_ms, look.state.duration_ms);
    canvas_fill_rect(canvas, (Rect){BAR_LEFT, BAR_Y, BAR_WIDTH, BAR_HEIGHT}, palette->faint);
    canvas_fill_rect(canvas, (Rect){BAR_LEFT, BAR_Y, played - BAR_LEFT, BAR_HEIGHT}, palette->ink);
    if (dial->grab != DIAL_GRAB_POSITION) {
        canvas_fill_rect(canvas, (Rect){played - 1, BAR_Y - 5, 2, 12}, palette->acc);
        return;
    }
    canvas_fill_rect(canvas, (Rect){played - 1, BAR_Y - 4, 2, 10}, palette->ink);
    int64_t moved = (int64_t)dial->marker_shown * dial->step_ms / MOTION_ONE;
    int64_t at = (int64_t)dial->marker_start_ms + moved;
    at = at < 0 ? 0 : (at > dial->last_ms ? dial->last_ms : at);
    int marker = bar_x((uint32_t)at, look.state.duration_ms);
    canvas_fill_rect(canvas, (Rect){marker - 1, BAR_Y - 6, 3, 14}, palette->acc);
    draw_pointer_down(canvas, (Point){marker, BAR_Y - 8}, 5, palette->acc);
}

static void draw_details(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    const Palette *palette = look.palette;
    const CatalogTrack *track = &screen->now.track;
    DrawText title = {.font = &FONT_NEODIAL_MEDIUM_15,
                      .color = palette->ink,
                      .align = DRAW_CENTER,
                      .max_width = TEXT_WIDTH};
    draw_text(canvas, title, (Point){CENTRE_X, TITLE_Y}, track->title);
    char detail[2 * CATALOG_TEXT_BYTES];
    catalog_join(detail, sizeof detail, track->artist, track->album_title);
    DrawText line = {.font = &FONT_NEODIAL_REGULAR_12,
                     .color = palette->mute,
                     .align = DRAW_CENTER,
                     .max_width = TEXT_WIDTH};
    draw_text(canvas, line, (Point){CENTRE_X, DETAIL_Y}, detail);
    char elapsed[12];
    char remaining[16] = "-";
    chrome_minutes_seconds(elapsed, look.state.position_ms);
    uint32_t left = look.state.duration_ms > look.state.position_ms
                        ? look.state.duration_ms - look.state.position_ms
                        : 0;
    chrome_minutes_seconds(remaining + 1, left);
    DrawText small = {.font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute};
    draw_text(canvas, small, (Point){BAR_LEFT, TIMES_Y}, elapsed);
    small.align = DRAW_RIGHT;
    draw_text(canvas, small, (Point){BAR_LEFT + BAR_WIDTH, TIMES_Y}, remaining);
    small.align = DRAW_CENTER;
    small.color = look.state.playing ? palette->mute : palette->acc;
    draw_text(canvas, small, (Point){CENTRE_X, TIMES_Y},
              look.state.playing ? look.state.format : "PAUSED");
}

void now_playing_draw(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    canvas_clear(canvas, look.palette->bg);
    chrome_status(canvas, look.palette, look.state.context, look.battery_percent);
    if (!screen->now.valid) {
        DrawText empty = {
            .font = &FONT_NEODIAL_REGULAR_12, .color = look.palette->mute, .align = DRAW_CENTER};
        draw_text(canvas, empty, (Point){CENTRE_X, 160}, "Nothing playing");
        return;
    }
    draw_covers(canvas, screen, look.state);
    draw_progress(canvas, &screen->dial, look);
    draw_details(canvas, screen, look);
    if (screen->dial.rise > 0) {
        draw_dial(canvas, screen, look);
    }
}
