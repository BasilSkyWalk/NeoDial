#include "fosios/now_playing.h"

#include "core/string_builder.h"
#include "fonts/fonts.h"
#include "fosios/chrome.h"
#include "fosios/draw.h"
#include "fosios/fonts.h"
#include "fosios/motion.h"

enum {
    SCREEN_WIDTH = 240,
    COVER_X = 120,
    COVER_Y = 128,
    COVER_RADIUS = 58,
    STEP_PIXELS = 130,
    TIMER_WIDTH = 120,
    RING_BARS = 96,
    RING_GAP = 6,
    RING_LENGTH = 24,
    SEEK_SLOW = 8,
    SEEK_MEDIUM = 20,
    SEEK_FAST = 40
};

void now_playing_open(NowPlaying *screen)
{
    screen->preview = 0;
    screen->preview_position = 0;
    screen->seeking = 0;
}

static bool has_track(const NowPlaying *screen, int offset)
{
    int slot = offset + NOW_PLAYING_LOOK_BACK;
    return slot >= 0 && slot < NOW_PLAYING_AROUND && screen->around[slot].valid;
}

NowPlayingTrack *now_playing_track(NowPlaying *screen, int offset)
{
    int slot = offset + NOW_PLAYING_LOOK_BACK;
    return slot >= 0 && slot < NOW_PLAYING_AROUND ? &screen->around[slot] : NULL;
}

bool now_playing_turn(NowPlaying *screen, int direction, uint32_t now_ms)
{
    int next = screen->preview + direction;
    if (!has_track(screen, next)) {
        screen->preview_position += direction * NOW_PLAYING_BUMP;
        if (screen->preview != 0) {
            screen->preview_until_ms = now_ms + NOW_PLAYING_PREVIEW_MS;
        }
        return false;
    }
    screen->preview = next;
    screen->preview_until_ms = now_ms + NOW_PLAYING_PREVIEW_MS;
    return true;
}

void now_playing_update(NowPlaying *screen, uint32_t now_ms, uint32_t fraction)
{
    if (screen->preview != 0 && (int32_t)(now_ms - screen->preview_until_ms) > 0) {
        screen->preview = 0;
    }
    screen->preview_position =
        motion_approach(screen->preview_position, screen->preview * MOTION_ONE, fraction);
}

bool now_playing_previewing(const NowPlaying *screen)
{
    return screen->preview != 0;
}

bool now_playing_animating(const NowPlaying *screen, uint32_t now_ms)
{
    (void)now_ms;
    return screen->preview != 0 || screen->preview_position != 0 || screen->seeking != 0;
}

uint32_t now_playing_seek_rate(const NowPlaying *screen, uint32_t now_ms)
{
    uint32_t held = now_ms - screen->seek_started_ms;
    if (held < NOW_PLAYING_SEEK_SLOW_MS) {
        return SEEK_SLOW;
    }
    return held < NOW_PLAYING_SEEK_FAST_MS ? SEEK_MEDIUM : SEEK_FAST;
}

static void track_detail(const CatalogTrack *track, char *buffer, size_t capacity, bool length)
{
    char pair[2 * CATALOG_TEXT_BYTES];
    catalog_join(pair, sizeof pair, track->artist, track->album_title);
    if (!length) {
        StringBuilder builder = string_builder_make(buffer, capacity);
        string_builder_append(&builder, pair);
        return;
    }
    char minutes[12];
    chrome_minutes_seconds(minutes, track->duration_ms);
    catalog_join(buffer, capacity, pair, minutes);
}

static void draw_cover_at(Canvas *canvas, const NowPlaying *screen, int offset, NowPlayingLook look)
{
    const NowPlayingTrack *entry = &screen->around[offset + NOW_PLAYING_LOOK_BACK];
    int32_t away = offset * MOTION_ONE - screen->preview_position;
    int32_t distance = away < 0 ? -away : away;
    int32_t shrink = distance > MOTION_ONE ? MOTION_ONE : distance;
    int radius = COVER_RADIUS - (int)(COVER_RADIUS * 2 * shrink / (5 * MOTION_ONE));
    int x = COVER_X + (int)(away * STEP_PIXELS / MOTION_ONE);
    if (x < -90 || x > SCREEN_WIDTH + 90) {
        return;
    }
    cover_draw(canvas, entry->art, (Point){x, COVER_Y}, radius, look.palette->bg);
    if (distance >= MOTION_ONE) {
        return;
    }
    int played = -1;
    if (offset == 0 && look.state.duration_ms > 0) {
        played = (int)((uint64_t)look.state.position_ms * RING_BARS / look.state.duration_ms);
    }
    RingStyle ring = {.inner_radius = radius + RING_GAP,
                      .bars = RING_BARS,
                      .length = RING_LENGTH * radius / COVER_RADIUS,
                      .played_bars = played,
                      .ring = offset == 0 ? look.state.ring : NULL,
                      .played = look.palette->ink,
                      .unplayed = look.palette->faint,
                      .playhead = look.palette->acc};
    cover_ring_draw(canvas, (Point){x, COVER_Y}, ring);
}

static void draw_covers(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    int centre =
        (screen->preview_position + (screen->preview_position < 0 ? -500 : 500)) / MOTION_ONE;
    for (int offset = centre - 1; offset <= centre + 1; offset++) {
        if (offset != centre && has_track(screen, offset)) {
            draw_cover_at(canvas, screen, offset, look);
        }
    }
    if (has_track(screen, centre)) {
        draw_cover_at(canvas, screen, centre, look);
    }
}

static void status_label(const NowPlaying *screen, NowPlayingLook look, char *label,
                         size_t capacity)
{
    StringBuilder builder = string_builder_make(label, capacity);
    if (screen->seeking != 0) {
        string_builder_append(&builder, screen->seeking > 0 ? "FAST FORWARD" : "REWIND");
    } else if (screen->preview != 0) {
        string_builder_append(&builder,
                              screen->preview > 0 ? "UP NEXT \xC2\xB7 " : "PREVIOUS \xC2\xB7 ");
        string_builder_append_unsigned(
            &builder, (uint32_t)(screen->preview > 0 ? screen->preview : -screen->preview));
    } else {
        string_builder_append(&builder, look.state.context);
    }
}

static void draw_preview_text(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    const Palette *palette = look.palette;
    const CatalogTrack *track = &screen->around[screen->preview + NOW_PLAYING_LOOK_BACK].track;
    DrawText title = {.font = &FONT_INTER_SEMIBOLD_16,
                      .color = palette->ink,
                      .align = DRAW_CENTER,
                      .max_width = 216};
    draw_text(canvas, title, (Point){120, 246}, track->title);
    char detail[3 * CATALOG_TEXT_BYTES];
    track_detail(track, detail, sizeof detail, true);
    DrawText line = {.font = &FONT_FOSIOS_REGULAR_12,
                     .color = palette->mute,
                     .align = DRAW_CENTER,
                     .max_width = 216};
    draw_text(canvas, line, (Point){120, 264}, detail);
    DrawText hint = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->acc, .align = DRAW_CENTER};
    draw_text(canvas, hint, (Point){120, 285}, "OK PLAYS IT \xC2\xB7 WAIT TO GO BACK");
    int32_t left = (int32_t)(screen->preview_until_ms - look.now_ms);
    if (left > 0) {
        int width = (int)(left * TIMER_WIDTH / NOW_PLAYING_PREVIEW_MS);
        canvas_fill_rect(canvas, (Rect){120 - width / 2, 293, width, 2}, palette->acc);
    }
}

static void draw_seek_bubble(Canvas *canvas, NowPlayingLook look, int direction)
{
    char time[16];
    char text[20];
    chrome_minutes_seconds(time, look.state.position_ms);
    StringBuilder builder = string_builder_make(text, sizeof text);
    string_builder_append(&builder, direction > 0 ? "\xC2\xBB " : "\xC2\xAB ");
    string_builder_append(&builder, time);
    draw_pill(canvas, (Rect){COVER_X - 40, COVER_Y - 15, 80, 30}, look.palette->bg);
    DrawText style = {
        .font = &FONT_FOSIOS_MEDIUM_15, .color = look.palette->ink, .align = DRAW_CENTER};
    draw_text(canvas, style, (Point){COVER_X, COVER_Y + 6}, text);
}

static void draw_current_text(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    const Palette *palette = look.palette;
    const CatalogTrack *track = &screen->around[NOW_PLAYING_LOOK_BACK].track;
    DrawText title = {.font = &FONT_INTER_SEMIBOLD_16,
                      .color = palette->ink,
                      .align = DRAW_CENTER,
                      .max_width = 216};
    draw_text(canvas, title, (Point){120, 246}, track->title);
    char detail[2 * CATALOG_TEXT_BYTES];
    track_detail(track, detail, sizeof detail, false);
    DrawText line = {.font = &FONT_FOSIOS_REGULAR_12,
                     .color = palette->mute,
                     .align = DRAW_CENTER,
                     .max_width = 216};
    draw_text(canvas, line, (Point){120, 264}, detail);
    DrawText hint = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->acc, .align = DRAW_CENTER};
    if (screen->seeking != 0) {
        draw_text(canvas, hint, (Point){120, 283}, "SPEEDS UP THE LONGER YOU HOLD");
    } else if (look.state.ring != NULL && !ring_any_heard(look.state.ring)) {
        draw_text(canvas, hint, (Point){120, 283}, "FIRST LISTEN \xC2\xB7 DRAWING AS IT PLAYS");
    }
    char elapsed[12];
    char remaining[16] = "-";
    chrome_minutes_seconds(elapsed, look.state.position_ms);
    uint32_t left = look.state.duration_ms > look.state.position_ms
                        ? look.state.duration_ms - look.state.position_ms
                        : 0;
    chrome_minutes_seconds(remaining + 1, left);
    DrawText small = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute};
    draw_text(canvas, small, (Point){12, 304}, elapsed);
    small.align = DRAW_RIGHT;
    draw_text(canvas, small, (Point){228, 304}, remaining);
    DrawText middle = {.font = &FONT_FOSIOS_REGULAR_11,
                       .color = look.state.playing ? palette->mute : palette->acc,
                       .align = DRAW_CENTER};
    draw_text(canvas, middle, (Point){120, 304}, look.state.playing ? look.state.format : "PAUSED");
}

void now_playing_draw(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    canvas_clear(canvas, look.palette->bg);
    char label[CATALOG_TEXT_BYTES + 16];
    status_label(screen, look, label, sizeof label);
    chrome_status(canvas, look.palette, label, look.battery_percent);
    if (!has_track(screen, 0)) {
        DrawText empty = {
            .font = &FONT_FOSIOS_REGULAR_12, .color = look.palette->mute, .align = DRAW_CENTER};
        draw_text(canvas, empty, (Point){120, 160}, "Nothing playing");
        return;
    }
    draw_covers(canvas, screen, look);
    if (screen->preview != 0) {
        draw_pointer_down(canvas, (Point){120, 39}, 6, look.palette->acc);
        draw_preview_text(canvas, screen, look);
        return;
    }
    draw_current_text(canvas, screen, look);
    if (screen->seeking != 0) {
        draw_seek_bubble(canvas, look, screen->seeking);
    }
}
