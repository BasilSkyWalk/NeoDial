#include "fosios/home_view.h"

#include "core/string_builder.h"
#include "fonts/fonts.h"
#include "fosios/chrome.h"
#include "fosios/draw.h"
#include "fosios/fonts.h"
#include "fosios/motion.h"

enum {
    DIAL_X = 120,
    DIAL_Y = 430,
    DIAL_RADIUS = 206,
    LABEL_RADIUS = 176,
    DEGREES_PER_SOURCE = 3000,
    DEGREES_PER_TICK = 750,
    TICKS_PER_SOURCE = 4,
    VISIBLE_DEGREES = 5000,
    ARC_HALF = 5400,
    LABEL_X = 16,
    LABEL_BASELINE = 49,
    DOTS_Y = 306
};

static const char *const SOURCE_NAMES[HOME_SOURCE_COUNT] = {
    [HOME_PLAYLISTS] = "Playlists", [HOME_SHELF] = "Shelf", [HOME_PLAYING] = "Playing",
    [HOME_RADIO] = "Radio",         [HOME_BOOKS] = "Books", [HOME_PODCASTS] = "Podcasts",
    [HOME_SETTINGS] = "Settings",
};

typedef struct Readout {
    Canvas *canvas;
    const HomeView *view;
    uint8_t alpha;
} Readout;

const char *home_source_name(HomeSource source)
{
    return SOURCE_NAMES[source];
}

static Color faded(const Readout *readout, Color color)
{
    return draw_fade(readout->view->palette->bg, color, readout->alpha);
}

static void text(const Readout *readout, DrawText style, Point baseline, const char *value)
{
    style.color = faded(readout, style.color);
    draw_text(readout->canvas, style, baseline, value);
}

static void label(const Readout *readout, const char *value)
{
    DrawText style = {
        .font = &FONT_FOSIOS_REGULAR_10, .color = readout->view->palette->mute, .max_width = 208};
    text(readout, style, (Point){LABEL_X, LABEL_BASELINE}, value);
}

static void cover(const Readout *readout, Point centre, int radius)
{
    const Palette *palette = readout->view->palette;
    draw_disc(readout->canvas, centre, 2 * radius, faded(readout, palette->faint));
    draw_disc(readout->canvas, centre, 5, palette->bg);
}

static void playing_readout(const Readout *readout)
{
    const HomePlaying *playing = &readout->view->playing;
    const Palette *palette = readout->view->palette;
    label(readout, playing->playing ? "NOW PLAYING" : "PAUSED");
    cover(readout, (Point){50, 98}, 28);
    DrawText title = {.font = &FONT_FOSIOS_MEDIUM_15, .color = palette->ink, .max_width = 124};
    text(readout, title, (Point){100, 90}, playing->title);
    DrawText detail = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute, .max_width = 124};
    text(readout, detail, (Point){100, 107}, playing->detail);
    char elapsed[12];
    char length[12];
    char times[28];
    chrome_minutes_seconds(elapsed, playing->position_ms);
    chrome_minutes_seconds(length, playing->duration_ms);
    StringBuilder builder = string_builder_make(times, sizeof times);
    string_builder_append(&builder, elapsed);
    string_builder_append(&builder, " / ");
    string_builder_append(&builder, length);
    DrawText small = {.font = &FONT_FOSIOS_REGULAR_10, .color = palette->mute};
    text(readout, small, (Point){100, 126}, times);
    text(readout, small, (Point){100, 140}, playing->format);
}

static void shelf_strip(const Readout *readout, const HomeShelf *shelf)
{
    const Palette *palette = readout->view->palette;
    uint32_t count = shelf->albums < 104 ? shelf->albums : 104;
    int width = count > 0 ? 208 / (int)count : 0;
    for (uint32_t index = 0; index < count && width > 0; index++) {
        bool current = index == shelf->current;
        int height = current ? 28 : 18;
        Color color = current ? palette->ink : (index % 2 ? palette->faint : palette->mute);
        Rect bar = {16 + (int)index * width, 156 - height, width - 1, height};
        canvas_fill_rect(readout->canvas, bar, faded(readout, color));
    }
}

static void shelf_readout(const Readout *readout)
{
    const HomeShelf *shelf = &readout->view->shelf;
    const Palette *palette = readout->view->palette;
    char heading[40];
    StringBuilder builder = string_builder_make(heading, sizeof heading);
    string_builder_append(&builder, "SHELF \xC2\xB7 ");
    string_builder_append_unsigned(&builder, shelf->albums);
    string_builder_append(&builder, " ALBUMS \xC2\xB7 A\xE2\x80\x93Z");
    label(readout, heading);
    if (shelf->albums == 0) {
        DrawText empty = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute};
        text(readout, empty, (Point){16, 90}, "No albums on the card yet");
        return;
    }
    cover(readout, (Point){46, 90}, 23);
    DrawText title = {.font = &FONT_FOSIOS_MEDIUM_15, .color = palette->ink, .max_width = 136};
    text(readout, title, (Point){88, 84}, shelf->title);
    DrawText detail = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute, .max_width = 136};
    text(readout, detail, (Point){88, 101}, shelf->detail);
    shelf_strip(readout, shelf);
}

static void settings_row(const Readout *readout, int row, const char *key, const char *value)
{
    const Palette *palette = readout->view->palette;
    int baseline = 74 + row * 24;
    DrawText name = {.font = &FONT_INTER_REGULAR_12, .color = palette->mute};
    text(readout, name, (Point){16, baseline}, key);
    DrawText shown = {.font = &FONT_INTER_REGULAR_12, .color = palette->ink, .align = DRAW_RIGHT};
    text(readout, shown, (Point){224, baseline}, value);
    if (row < 3) {
        canvas_fill_rect(readout->canvas, (Rect){16, baseline + 9, 208, 1},
                         faded(readout, palette->faint));
    }
}

static void settings_readout(const Readout *readout)
{
    const HomeSettings *settings = &readout->view->settings;
    label(readout, "SETTINGS");
    settings_row(readout, 0, "Bluetooth", settings->bluetooth);
    settings_row(readout, 1, "Equalizer", settings->equalizer);
    settings_row(readout, 2, "Sleep timer", settings->sleep_timer);
    settings_row(readout, 3, "Battery", settings->battery);
}

static void playlist_row(const Readout *readout, const PlaylistRow *row, int index)
{
    const Palette *palette = readout->view->palette;
    int baseline = 72 + index * 32;
    canvas_fill_rect(readout->canvas, (Rect){16, baseline - 11, 4, 25}, faded(readout, row->color));
    DrawText name = {.font = &FONT_INTER_REGULAR_12, .color = palette->ink, .max_width = 190};
    text(readout, name, (Point){28, baseline}, row->name);
    char detail[32];
    StringBuilder builder = string_builder_make(detail, sizeof detail);
    string_builder_append_unsigned(&builder, row->songs);
    string_builder_append(&builder, " SONGS \xC2\xB7 ");
    string_builder_append_unsigned(&builder, row->minutes);
    string_builder_append(&builder, " MIN");
    DrawText small = {.font = &FONT_FOSIOS_REGULAR_10, .color = palette->mute};
    text(readout, small, (Point){28, baseline + 12}, detail);
}

static void playlists_readout(const Readout *readout)
{
    const HomePlaylists *playlists = &readout->view->playlists;
    char heading[24];
    StringBuilder builder = string_builder_make(heading, sizeof heading);
    string_builder_append(&builder, "PLAYLISTS \xC2\xB7 ");
    string_builder_append_unsigned(&builder, playlists->count);
    label(readout, heading);
    for (int index = 0; index < HOME_PLAYLIST_ROWS; index++) {
        if (playlists->rows[index].valid) {
            playlist_row(readout, &playlists->rows[index], index);
        }
    }
    DrawText note = {.font = &FONT_FOSIOS_REGULAR_10, .color = readout->view->palette->mute};
    text(readout, note, (Point){16, 180}, "EACH ONE IS ALSO A RADIO STATION");
}

static void plain_readout(const Readout *readout, HomeSource source)
{
    char heading[24];
    StringBuilder builder = string_builder_make(heading, sizeof heading);
    for (const char *letter = home_source_name(source); *letter != '\0'; letter++) {
        char value = *letter;
        string_builder_append_char(&builder,
                                   value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
    }
    label(readout, heading);
    DrawText note = {.font = &FONT_FOSIOS_REGULAR_11, .color = readout->view->palette->mute};
    text(readout, note, (Point){16, 90}, "Coming in a later update");
}

static void draw_readout(const Readout *readout, HomeSource source)
{
    switch (source) {
    case HOME_PLAYING:
        playing_readout(readout);
        return;
    case HOME_SHELF:
        shelf_readout(readout);
        return;
    case HOME_SETTINGS:
        settings_readout(readout);
        return;
    case HOME_PLAYLISTS:
        playlists_readout(readout);
        return;
    case HOME_RADIO:
    case HOME_BOOKS:
    case HOME_PODCASTS:
    case HOME_SOURCE_COUNT:
        plain_readout(readout, source);
        return;
    }
}

static int offset_of(const Home *home, int index_thousandths)
{
    return (int)(((int64_t)index_thousandths - home->position) * DEGREES_PER_SOURCE / MOTION_ONE);
}

static void draw_ticks(Canvas *canvas, const Home *home, const Palette *palette)
{
    DrawPolar outer = {DIAL_X, DIAL_Y, DIAL_RADIUS};
    int last = TICKS_PER_SOURCE * (home->sources.count - 1);
    for (int tick = -2; tick <= last + 2; tick++) {
        int angle = offset_of(home, tick * MOTION_ONE / TICKS_PER_SOURCE);
        if (angle > VISIBLE_DEGREES || angle < -VISIBLE_DEGREES) {
            continue;
        }
        bool major = tick % TICKS_PER_SOURCE == 0 && tick >= 0 && tick <= last;
        DrawPolar inner = {DIAL_X, DIAL_Y, DIAL_RADIUS - (major ? 10 : 4)};
        draw_line(canvas, draw_polar_point(outer, angle), draw_polar_point(inner, angle),
                  major ? palette->ink : palette->mute);
    }
}

static void draw_end_stops(Canvas *canvas, const Home *home, const Palette *palette)
{
    int ends[2] = {-600, (home->sources.count - 1) * MOTION_ONE + 600};
    for (int end = 0; end < 2; end++) {
        int angle = offset_of(home, ends[end]);
        if (angle > VISIBLE_DEGREES || angle < -VISIBLE_DEGREES) {
            continue;
        }
        DrawPolar from = {DIAL_X, DIAL_Y, DIAL_RADIUS};
        DrawPolar to = {DIAL_X, DIAL_Y, DIAL_RADIUS + 8};
        draw_thick_line(canvas, draw_polar_point(from, angle), draw_polar_point(to, angle),
                        palette->ink);
    }
}

static const Font *source_font(int closeness)
{
    if (closeness > 700) {
        return &FONT_FOSIOS_MEDIUM_24;
    }
    return closeness > 350 ? &FONT_INTER_SEMIBOLD_16 : &FONT_INTER_REGULAR_12;
}

static void draw_source_names(Canvas *canvas, const Home *home, const Palette *palette)
{
    DrawPolar ring = {DIAL_X, DIAL_Y, LABEL_RADIUS};
    for (int index = 0; index < home->sources.count; index++) {
        int away = index * MOTION_ONE - home->position;
        if (away > 1900 || away < -1900) {
            continue;
        }
        int closeness = MOTION_ONE - (away < 0 ? -away : away);
        closeness = closeness < 0 ? 0 : closeness;
        Point spot = draw_polar_point(ring, offset_of(home, index * MOTION_ONE));
        DrawText style = {.font = source_font(closeness),
                          .color = closeness > 500 ? palette->ink : palette->mute,
                          .align = DRAW_CENTER};
        spot.y += 8 + closeness * 2 / MOTION_ONE;
        draw_text(canvas, style, spot, home_source_name(home->sources.list[index]));
    }
}

static void draw_pointer_and_dots(Canvas *canvas, const Home *home, const Palette *palette)
{
    draw_pointer_down(canvas, (Point){120, 214}, 6, palette->acc);
    draw_thick_line(canvas, (Point){119, 224}, (Point){119, 234}, palette->acc);
    int count = home->sources.count;
    int first = 120 - (count - 1) * 5;
    int current = (home->position + MOTION_ONE / 2) / MOTION_ONE;
    for (int index = 0; index < count; index++) {
        bool on = index == current;
        draw_disc(canvas, (Point){first + index * 10, DOTS_Y}, on ? 5 : 4,
                  on ? palette->acc : palette->faint);
    }
}

void home_view_draw(Canvas *canvas, const Home *home, const HomeView *view, uint32_t now_ms)
{
    const Palette *palette = view->palette;
    canvas_clear(canvas, palette->bg);
    chrome_clock_status(canvas, palette, view->clock, view->battery_percent);
    Readout readout = {canvas, view, home_readout_alpha(home, now_ms)};
    draw_readout(&readout, home->readout);
    draw_arc(canvas, (DrawPolar){DIAL_X, DIAL_Y, DIAL_RADIUS}, -ARC_HALF, ARC_HALF, palette->ink);
    draw_ticks(canvas, home, palette);
    draw_end_stops(canvas, home, palette);
    draw_source_names(canvas, home, palette);
    draw_pointer_and_dots(canvas, home, palette);
}
