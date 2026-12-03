#include "fosios/home_view.h"

#include "core/string_builder.h"
#include "fonts/fonts.h"
#include "fosios/chrome.h"
#include "fosios/draw.h"
#include "fosios/fonts.h"
#include "fosios/motion.h"
#include "radio/band.h"

enum {
    LABEL_REACH = 1300,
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
    DOTS_Y = 306,
    RADIO_BAND_Y = 140,
    RADIO_PIXELS = 8,
    RADIO_REACH = 13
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

static void cover(const Readout *readout, CoverArt art, Point centre, int radius)
{
    if (readout->alpha < 128) {
        return;
    }
    cover_draw(readout->canvas, art, centre, radius, readout->view->palette->bg);
}

static void playing_readout(const Readout *readout)
{
    const HomePlaying *playing = &readout->view->playing;
    const Palette *palette = readout->view->palette;
    label(readout, playing->playing ? "NOW PLAYING" : "PAUSED");
    cover(readout, playing->art, (Point){50, 98}, 28);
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
    uint32_t count = shelf->albums < HOME_STRIP_ALBUMS ? shelf->albums : HOME_STRIP_ALBUMS;
    int width = count > 0 ? 208 / (int)count : 0;
    for (uint32_t index = 0; index < count && width > 0; index++) {
        bool current = index == shelf->current;
        int height = current ? 28 : 18;
        Color color = shelf->strip[index];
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
    cover(readout, shelf->art, (Point){46, 90}, 23);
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

static void radio_band(const Readout *readout, const HomeRadio *radio, int nearest)
{
    const Palette *palette = readout->view->palette;
    canvas_fill_rect(readout->canvas, (Rect){16, RADIO_BAND_Y, 208, 1},
                     faded(readout, palette->ink));
    int32_t centre = radio->position / BAND_ONE;
    for (int step = -RADIO_REACH; step <= RADIO_REACH; step++) {
        bool major = (centre + step) % 5 == 0;
        int height = major ? 10 : 5;
        Color color = faded(readout, major ? palette->ink : palette->mute);
        canvas_fill_rect(readout->canvas,
                         (Rect){120 + step * RADIO_PIXELS, RADIO_BAND_Y - height, 1, height},
                         color);
    }
    DrawText name = {.font = &FONT_FOSIOS_REGULAR_10, .color = palette->mute, .align = DRAW_CENTER};
    for (int index = 0; index < radio->band.count; index++) {
        int32_t away = band_station_position(index) - centre * BAND_ONE;
        int x = 120 + (int)(away * RADIO_PIXELS / BAND_ONE);
        if (index != nearest && x > 30 && x < 210) {
            const Station *station = &radio->band.stations->list[radio->band.list[index]];
            text(readout, name, (Point){x, RADIO_BAND_Y + 16}, station->name);
        }
    }
    canvas_fill_rect(readout->canvas, (Rect){119, RADIO_BAND_Y - 18, 3, 24},
                     faded(readout, palette->acc));
}

static void radio_readout(const Readout *readout)
{
    const HomeRadio *radio = &readout->view->radio;
    const Palette *palette = readout->view->palette;
    if (radio->band.count == 0) {
        label(readout, "RADIO");
        DrawText note = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute};
        text(readout, note, (Point){16, 90}, "A station needs an hour of music");
        return;
    }
    label(readout, radio->on_air ? "RADIO \xC2\xB7 ON AIR" : "RADIO \xC2\xB7 TUNING");
    int nearest = band_nearest(radio->position, radio->band.count).station;
    const Station *station = &radio->band.stations->list[radio->band.list[nearest]];
    DrawText title = {.font = &FONT_FOSIOS_MEDIUM_24, .color = palette->ink, .max_width = 208};
    text(readout, title, (Point){16, 80}, station->name);
    DrawText detail = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute, .max_width = 208};
    text(readout, detail, (Point){16, 99}, radio->song);
    radio_band(readout, radio, nearest);
}

static void spoken_heading(const Readout *readout, const char *name, uint32_t count,
                           const char *what)
{
    char heading[40];
    StringBuilder builder = string_builder_make(heading, sizeof heading);
    string_builder_append(&builder, name);
    string_builder_append(&builder, " \xC2\xB7 ");
    string_builder_append_unsigned(&builder, count);
    string_builder_append(&builder, what);
    label(readout, heading);
}

static void spoken_text(const Readout *readout, const HomeSpoken *spoken, int x)
{
    const Palette *palette = readout->view->palette;
    DrawText title = {.font = &FONT_FOSIOS_MEDIUM_15, .color = palette->ink, .max_width = 224 - x};
    text(readout, title, (Point){x, 80}, spoken->title);
    DrawText detail = {
        .font = &FONT_FOSIOS_REGULAR_10, .color = palette->acc, .max_width = 224 - x};
    text(readout, detail, (Point){x, 97}, spoken->detail);
}

static void books_readout(const Readout *readout)
{
    const HomeSpoken *books = &readout->view->books;
    if (books->in_progress > 0) {
        spoken_heading(readout, "BOOKS", books->in_progress, " IN PROGRESS");
    } else {
        spoken_heading(readout, "BOOKS", books->count, books->count == 1 ? " BOOK" : " BOOKS");
    }
    Color spine = faded(readout, books->color);
    canvas_fill_rect(readout->canvas, (Rect){16, 58, 44, 60}, spine);
    canvas_fill_rect(readout->canvas, (Rect){16, 72, 44, 6},
                     faded(readout, draw_fade(books->color, 0xFFFF, 64)));
    spoken_text(readout, books, 72);
}

static void podcasts_readout(const Readout *readout)
{
    const HomeSpoken *podcasts = &readout->view->podcasts;
    spoken_heading(readout, "PODCASTS", podcasts->count, podcasts->count == 1 ? " SHOW" : " SHOWS");
    canvas_fill_rect(readout->canvas, (Rect){16, 58, 48, 48}, faded(readout, podcasts->color));
    draw_disc(readout->canvas, (Point){40, 82}, 24,
              faded(readout, draw_fade(podcasts->color, 0xFFFF, 64)));
    spoken_text(readout, podcasts, 76);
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
        radio_readout(readout);
        return;
    case HOME_BOOKS:
        books_readout(readout);
        return;
    case HOME_PODCASTS:
        podcasts_readout(readout);
        return;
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
    if (closeness >= MOTION_ONE - HOME_NUDGE) {
        return &FONT_FOSIOS_MEDIUM_24;
    }
    return closeness > 350 ? &FONT_INTER_SEMIBOLD_16 : &FONT_INTER_REGULAR_12;
}

static void draw_source_names(Canvas *canvas, const Home *home, const Palette *palette)
{
    DrawPolar ring = {DIAL_X, DIAL_Y, LABEL_RADIUS};
    for (int index = 0; index < home->sources.count; index++) {
        int away = index * MOTION_ONE - home->position;
        if (away > LABEL_REACH || away < -LABEL_REACH) {
            continue;
        }
        int distance = away < 0 ? -away : away;
        int closeness = MOTION_ONE - distance;
        closeness = closeness < 0 ? 0 : closeness;
        Color quiet = palette->mute;
        if (distance > MOTION_ONE) {
            uint8_t left = (uint8_t)((LABEL_REACH - distance) * COLOR_ALPHA_OPAQUE /
                                     (LABEL_REACH - MOTION_ONE));
            quiet = draw_fade(palette->bg, palette->mute, left);
        }
        Point spot = draw_polar_point(ring, offset_of(home, index * MOTION_ONE));
        DrawText style = {.font = source_font(closeness),
                          .color = closeness > 500 ? palette->ink : quiet,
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
