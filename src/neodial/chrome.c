#include "neodial/chrome.h"

#include "core/string_builder.h"
#include "fonts/fonts.h"
#include "gfx/text.h"
#include "hal/display.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "ui/label.h"

enum {
    SCREEN_WIDTH = HAL_DISPLAY_SHORT_SIDE,
    STATUS_BASELINE = 18,
    STATUS_LEFT = 12,
    STATUS_GAP = 8,
    BATTERY_LEFT = 206,
    PERCENT_RIGHT = 201,
    PLAY_MID = 13,
    PLAY_WIDTH = 14,
    TOAST_TOP = 30,
    TOAST_HEIGHT = 24,
    TOAST_PADDING = 14,
    VOLUME_TOP = 284,
    HINT_BASELINE = 300,
    NOTICE_TOP = 150,
    NOTICE_LINE_GAP = 22,
    NOTICE_ROWS = 4,
    NOTICE_MARGIN = 16,
    NOTICE_LINE_BYTES = 96,
    SPLASH_RING_Y = 130,
    SPLASH_RING_RADIUS = 38,
    SPLASH_DOT_HALVES = 10,
    SPLASH_NAME_BASELINE = 212,
    SPLASH_CAPTION_BASELINE = 236,
    FULL_TURN = 36000
};

const char CHROME_PRODUCT_NAME[] = "NeoDial";
static const char HOLD_FOR_HOME[] = "HOLD OK FOR HOME";
static const char NOT_BUILT[] = "Not built yet";

static struct {
    bool percent;
    ChromePlay play;
} status;

bool chrome_set_status(bool percent, ChromePlay play)
{
    bool changed = status.percent != percent || status.play != play;
    status.percent = percent;
    status.play = play;
    return changed;
}

static int battery(Canvas *canvas, const Palette *palette, int percent)
{
    Color ink = palette->ink;
    int left = BATTERY_LEFT;
    if (status.percent && percent >= 0) {
        char text[8];
        StringBuilder builder = string_builder_make(text, sizeof text);
        string_builder_append_unsigned(&builder, (uint32_t)percent);
        string_builder_append_char(&builder, '%');
        DrawText style = {.font = &FONT_NEODIAL_REGULAR_11, .color = ink, .align = DRAW_RIGHT};
        draw_text(canvas, style, (Point){PERCENT_RIGHT, STATUS_BASELINE}, text);
        left = PERCENT_RIGHT - text_width(&FONT_NEODIAL_REGULAR_11, text);
    }
    if (status.play == CHROME_PLAYING) {
        draw_pointer_right(canvas, (Point){left - 6, PLAY_MID}, 4, ink);
        left -= PLAY_WIDTH;
    } else if (status.play == CHROME_PAUSED) {
        canvas_fill_rect(canvas, (Rect){left - 12, PLAY_MID - 4, 2, 9}, ink);
        canvas_fill_rect(canvas, (Rect){left - 8, PLAY_MID - 4, 2, 9}, ink);
        left -= PLAY_WIDTH;
    }
    canvas_fill_rect(canvas, (Rect){206, 9, 19, 1}, ink);
    canvas_fill_rect(canvas, (Rect){206, 17, 19, 1}, ink);
    canvas_fill_rect(canvas, (Rect){206, 9, 1, 9}, ink);
    canvas_fill_rect(canvas, (Rect){224, 9, 1, 9}, ink);
    canvas_fill_rect(canvas, (Rect){225, 12, 2, 3}, ink);
    int fill = percent < 0 ? 15 : percent * 15 / 100;
    canvas_fill_rect(canvas, (Rect){208, 11, fill, 5}, ink);
    return left;
}

void chrome_status(Canvas *canvas, const Palette *palette, const char *label, int battery_percent)
{
    int left = battery(canvas, palette, battery_percent);
    DrawText style = {.font = &FONT_NEODIAL_REGULAR_11,
                      .color = palette->mute,
                      .max_width = left - STATUS_LEFT - STATUS_GAP};
    draw_text(canvas, style, (Point){STATUS_LEFT, STATUS_BASELINE}, label);
}

void chrome_clock_status(Canvas *canvas, const Palette *palette, const char *clock,
                         int battery_percent)
{
    DrawText style = {.font = &FONT_NEODIAL_REGULAR_11, .color = palette->ink};
    draw_text(canvas, style, (Point){STATUS_LEFT, STATUS_BASELINE}, clock);
    (void)battery(canvas, palette, battery_percent);
}

void chrome_toast(Canvas *canvas, const Palette *palette, const char *text)
{
    int width = text_width(&FONT_NEODIAL_REGULAR_12, text) + 2 * TOAST_PADDING;
    Rect pill = {(SCREEN_WIDTH - width) / 2, TOAST_TOP, width, TOAST_HEIGHT};
    draw_pill(canvas, pill, palette->sel_bg);
    DrawText style = {
        .font = &FONT_NEODIAL_REGULAR_12, .color = palette->sel_ink, .align = DRAW_CENTER};
    draw_text(canvas, style, (Point){SCREEN_WIDTH / 2, TOAST_TOP + 16}, text);
}

void chrome_hold(Canvas *canvas, const Palette *palette, const char *text, int done, int most)
{
    int width = text_width(&FONT_NEODIAL_REGULAR_12, text) + 2 * TOAST_PADDING;
    Rect pill = {(SCREEN_WIDTH - width) / 2, TOAST_TOP, width, TOAST_HEIGHT};
    draw_pill(canvas, pill, palette->sel_bg);
    DrawText style = {
        .font = &FONT_NEODIAL_REGULAR_12, .color = palette->sel_ink, .align = DRAW_CENTER};
    draw_text(canvas, style, (Point){SCREEN_WIDTH / 2, TOAST_TOP + 15}, text);
    Rect line = {pill.x + TOAST_PADDING, TOAST_TOP + 19, width - 2 * TOAST_PADDING, 2};
    canvas_fill_rect(canvas, line, palette->sel_mute);
    line.width = most > 0 ? line.width * done / most : 0;
    canvas_fill_rect(canvas, line, palette->acc);
}

void chrome_volume(Canvas *canvas, const Palette *palette, int level, int most)
{
    draw_pill(canvas, (Rect){40, VOLUME_TOP, 160, 24}, palette->sel_bg);
    DrawText style = {.font = &FONT_NEODIAL_REGULAR_11, .color = palette->sel_ink};
    draw_text(canvas, style, (Point){54, VOLUME_TOP + 16}, "VOL");
    canvas_fill_rect(canvas, (Rect){84, VOLUME_TOP + 11, 100, 3}, palette->sel_mute);
    int filled = most > 0 ? level * 100 / most : 0;
    canvas_fill_rect(canvas, (Rect){84, VOLUME_TOP + 11, filled, 3}, palette->acc);
}

void chrome_placeholder(Canvas *canvas, const Palette *palette, const char *label,
                        int battery_percent)
{
    canvas_clear(canvas, palette->bg);
    chrome_status(canvas, palette, label, battery_percent);
    DrawText title = {.font = &FONT_NEODIAL_MEDIUM_15, .color = palette->ink, .align = DRAW_CENTER};
    draw_text(canvas, title, (Point){SCREEN_WIDTH / 2, 160}, NOT_BUILT);
    DrawText hint = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, hint, (Point){SCREEN_WIDTH / 2, HINT_BASELINE}, HOLD_FOR_HOME);
}

void chrome_progress(Canvas *canvas, const Palette *palette, const char *title, const char *detail)
{
    canvas_clear(canvas, palette->bg);
    chrome_status(canvas, palette, "LIBRARY", -1);
    DrawText heading = {
        .font = &FONT_NEODIAL_MEDIUM_15, .color = palette->ink, .align = DRAW_CENTER};
    draw_text(canvas, heading, (Point){SCREEN_WIDTH / 2, 160}, title);
    DrawText count = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, count, (Point){SCREEN_WIDTH / 2, 182}, detail);
}

void chrome_splash(Canvas *canvas, const Palette *palette, const char *caption,
                   int dot_centidegrees, int press)
{
    canvas_clear(canvas, palette->bg);
    int radius = SPLASH_RING_RADIUS - press;
    for (int ring = 0; ring < 2; ring++) {
        DrawPolar polar = {SCREEN_WIDTH / 2, SPLASH_RING_Y, radius + ring};
        draw_arc(canvas, polar, 0, FULL_TURN, palette->faint);
    }
    DrawPolar track = {SCREEN_WIDTH / 2, SPLASH_RING_Y, radius};
    draw_disc(canvas, draw_polar_point(track, dot_centidegrees), SPLASH_DOT_HALVES + 2 * press,
              palette->acc);
    if (window_ready()) {
        DrawText name = {
            .font = &FONT_NEODIAL_MEDIUM_24, .color = palette->ink, .align = DRAW_CENTER};
        draw_text(canvas, name, (Point){SCREEN_WIDTH / 2, SPLASH_NAME_BASELINE},
                  CHROME_PRODUCT_NAME);
    }
    DrawText note = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, note, (Point){SCREEN_WIDTH / 2, SPLASH_CAPTION_BASELINE}, caption);
}

void chrome_notice(Canvas *canvas, const Palette *palette, const char *title, const char *message)
{
    canvas_clear(canvas, palette->bg);
    chrome_status(canvas, palette, title, -1);
    DrawText style = {.font = &FONT_NEODIAL_MEDIUM_15, .color = palette->ink, .align = DRAW_CENTER};
    char line[NOTICE_LINE_BYTES];
    const char *rest = message;
    int baseline = NOTICE_TOP;
    for (int row = 0; row < NOTICE_ROWS && *rest != '\0'; row++) {
        LabelRow fit = label_wrap(style.font, rest, SCREEN_WIDTH - 2 * NOTICE_MARGIN);
        size_t bytes = fit.byte_count < sizeof line - 1 ? fit.byte_count : sizeof line - 1;
        for (size_t index = 0; index < bytes; index++) {
            line[index] = rest[index];
        }
        line[bytes] = '\0';
        draw_text(canvas, style, (Point){SCREEN_WIDTH / 2, baseline}, line);
        rest += fit.byte_count;
        while (*rest == ' ') {
            rest++;
        }
        baseline += NOTICE_LINE_GAP;
    }
}

void chrome_minutes_seconds(char *text, uint32_t milliseconds)
{
    uint32_t seconds = milliseconds / 1000;
    StringBuilder builder = string_builder_make(text, 12);
    string_builder_append_unsigned(&builder, seconds / 60);
    string_builder_append_char(&builder, ':');
    string_builder_append_char(&builder, (char)('0' + seconds % 60 / 10));
    string_builder_append_char(&builder, (char)('0' + seconds % 10));
}

void chrome_append_upper(StringBuilder *builder, const char *text)
{
    for (const char *letter = text; *letter != '\0'; letter++) {
        char value = *letter;
        string_builder_append_char(builder,
                                   value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
    }
}
