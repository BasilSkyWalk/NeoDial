#include "fosios/tuner.h"

#include "core/string_builder.h"
#include "fonts/fonts.h"
#include "fosios/chrome.h"
#include "fosios/draw.h"
#include "fosios/fonts.h"
#include "fosios/motion.h"
#include "gfx/text.h"
#include "radio/band.h"

enum {
    CENTRE_X = 120,
    PIXELS_PER_CLICK = 9,
    BAND_Y = 148,
    NAMES_Y = 126,
    CLICKS_SHOWN = 15,
    MAJOR_EVERY = 5,
    CARD_X = 40,
    CARD_Y = 216,
    CARD_RADIUS = 23,
    CARD_BARS = 56,
    NOISE_FRAME_MS = 50,
    ARC_Y = 452,
    ARC_RADIUS = 168,
    ARC_HALF = 4500,
    ARC_TICK = 375,
    ARC_TICKS_SHOWN = 4200,
    ARC_MAJOR_EVERY = 4,
    FULL = 255
};

void tuner_open(Tuner *tuner, int stations, int station)
{
    int32_t position = band_clamp(band_station_position(station), stations);
    *tuner = (Tuner){.target = position,
                     .shown = position,
                     .stations = stations,
                     .locked = TUNER_NO_STATION,
                     .resting = TUNER_NO_STATION};
}

void tuner_turn(Tuner *tuner, int direction, uint32_t now_ms)
{
    (void)now_ms;
    tuner->target = band_clamp(tuner->target + direction * BAND_ONE, tuner->stations);
}

void tuner_update(Tuner *tuner, uint32_t now_ms, uint32_t fraction)
{
    tuner->shown = motion_approach(tuner->shown, tuner->target, fraction);
    BandNearest nearest = band_nearest(tuner->target, tuner->stations);
    if (tuner->stations == 0 || band_clarity(nearest.distance) < BAND_ONE) {
        tuner->resting = TUNER_NO_STATION;
        return;
    }
    if (tuner->resting != nearest.station) {
        tuner->resting = nearest.station;
        tuner->rest_since_ms = now_ms;
    }
}

bool tuner_snap(Tuner *tuner, uint32_t now_ms)
{
    (void)now_ms;
    BandNearest nearest = band_nearest(tuner->target, tuner->stations);
    if (tuner->stations == 0 || nearest.distance == 0) {
        return false;
    }
    tuner->target = band_station_position(nearest.station);
    return true;
}

int tuner_ready(const Tuner *tuner, uint32_t now_ms)
{
    if (tuner->resting == TUNER_NO_STATION || tuner->resting == tuner->locked ||
        now_ms - tuner->rest_since_ms < TUNER_REST_MS) {
        return TUNER_NO_STATION;
    }
    return tuner->resting;
}

int tuner_nearest(const Tuner *tuner)
{
    return tuner->stations > 0 ? band_nearest(tuner->shown, tuner->stations).station
                               : TUNER_NO_STATION;
}

uint32_t tuner_clarity(const Tuner *tuner)
{
    return tuner->stations > 0 ? band_clarity(band_nearest(tuner->shown, tuner->stations).distance)
                               : 0;
}

uint32_t tuner_target_clarity(const Tuner *tuner)
{
    return tuner->stations > 0 ? band_clarity(band_nearest(tuner->target, tuner->stations).distance)
                               : 0;
}

bool tuner_animating(const Tuner *tuner)
{
    return tuner->shown != tuner->target;
}

void tuner_describe(const Station *station, char *buffer, uint32_t capacity)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    switch (station->rule) {
    case STATION_EVERYTHING:
        string_builder_append(&builder, "Your whole library");
        break;
    case STATION_PLAYLIST:
        string_builder_append(&builder, "From your playlist");
        break;
    case STATION_GENRE:
        string_builder_append(&builder, "Your ");
        string_builder_append(&builder, station->name);
        string_builder_append(&builder, " albums");
        break;
    case STATION_DECADE:
        string_builder_append(&builder, "Albums from the ");
        string_builder_append(&builder, station->name);
        break;
    case STATION_ARTIST:
        string_builder_append(&builder, station->name);
        break;
    case STATION_FAVORITES:
        string_builder_append(&builder, "Albums you marked");
        break;
    case STATION_FORGOTTEN:
        string_builder_append(&builder, "Not played in six months");
        break;
    case STATION_UNPLAYED:
        string_builder_append(&builder, "Songs you've never played");
        break;
    case STATION_LATE_NIGHT:
        string_builder_append(&builder, "What you play after ten");
        break;
    case STATION_RULE_COUNT:
        break;
    }
    string_builder_append(&builder, " \xC2\xB7 ");
    string_builder_append_unsigned(&builder, station->seconds / 3600);
    string_builder_append(&builder, " h");
}

static uint8_t alpha_of(uint32_t clarity)
{
    return (uint8_t)(clarity * FULL / BAND_ONE);
}

static const Station *band_station(TunerBand band, int index)
{
    return index >= 0 && index < band.count ? &band.stations->list[band.list[index]] : NULL;
}

static int x_of(int32_t position, int32_t shown)
{
    return CENTRE_X + (int)((int64_t)(position - shown) * PIXELS_PER_CLICK / BAND_ONE);
}

static void draw_heading(Canvas *canvas, const Station *station, uint32_t clarity, TunerLook look)
{
    const Palette *palette = look.palette;
    uint8_t alpha = (uint8_t)(90 + (FULL - 90) * clarity / BAND_ONE);
    DrawText name = {.font = &FONT_FOSIOS_MEDIUM_24,
                     .color = draw_fade(palette->bg, palette->ink, alpha),
                     .max_width = 216};
    draw_text(canvas, name, (Point){12, 66}, station->name);
    char description[TUNER_TEXT_BYTES];
    if (clarity > TUNER_NAMED) {
        tuner_describe(station, description, sizeof description);
    } else {
        StringBuilder builder = string_builder_make(description, sizeof description);
        string_builder_append(&builder, "Between stations");
    }
    DrawText line = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute, .max_width = 216};
    draw_text(canvas, line, (Point){12, 84}, description);
}

static void draw_ticks(Canvas *canvas, const Tuner *tuner, const Palette *palette)
{
    canvas_fill_rect(canvas, (Rect){0, BAND_Y, 240, 1}, palette->ink);
    int32_t lowest = band_lowest() / BAND_ONE;
    int32_t highest = band_highest(tuner->stations) / BAND_ONE;
    int32_t centre = tuner->shown / BAND_ONE;
    for (int32_t click = centre - CLICKS_SHOWN - 1; click <= centre + CLICKS_SHOWN + 1; click++) {
        int x = x_of(click * BAND_ONE, tuner->shown);
        if (x < 0 || x >= 240) {
            continue;
        }
        bool major = click % MAJOR_EVERY == 0;
        bool outside = click < lowest || click > highest;
        Color color = outside ? palette->faint : (major ? palette->ink : palette->mute);
        int height = major ? 14 : 7;
        canvas_fill_rect(canvas, (Rect){x, BAND_Y - height, 1, height}, color);
    }
}

static void draw_names(Canvas *canvas, const Tuner *tuner, int nearest, uint32_t clarity,
                       TunerLook look)
{
    const Palette *palette = look.palette;
    for (int index = 0; index < look.band.count; index++) {
        int x = x_of(band_station_position(index), tuner->shown);
        if (x < -50 || x > 290) {
            continue;
        }
        const Station *station = band_station(look.band, index);
        bool on = index == nearest && clarity > TUNER_NAMED;
        Color color = on ? palette->ink : palette->mute;
        DrawText name = {.font = &FONT_FOSIOS_REGULAR_10, .color = color, .align = DRAW_CENTER};
        draw_text(canvas, name, (Point){x, NAMES_Y}, station->name);
        if (station->mine) {
            int half = text_width(&FONT_FOSIOS_REGULAR_10, station->name) / 2;
            canvas_fill_rect(canvas, (Rect){x - half - 8, NAMES_Y - 7, 4, 4}, color);
        }
    }
}

static void draw_needle(Canvas *canvas, const Palette *palette)
{
    canvas_fill_rect(canvas, (Rect){CENTRE_X - 1, 131, 3, 31}, palette->acc);
    draw_pointer_down(canvas, (Point){CENTRE_X, 137}, 5, palette->acc);
}

static void draw_neighbours(Canvas *canvas, int nearest, TunerLook look)
{
    DrawText side = {
        .font = &FONT_FOSIOS_REGULAR_10, .color = look.palette->mute, .max_width = 104};
    char text[STATIONS_NAME_BYTES + 4];
    const Station *before = band_station(look.band, nearest - 1);
    if (before != NULL) {
        StringBuilder builder = string_builder_make(text, sizeof text);
        string_builder_append(&builder, "\xC2\xAB ");
        string_builder_append(&builder, before->name);
        draw_text(canvas, side, (Point){12, 175}, text);
    }
    const Station *after = band_station(look.band, nearest + 1);
    if (after != NULL) {
        StringBuilder builder = string_builder_make(text, sizeof text);
        string_builder_append(&builder, after->name);
        string_builder_append(&builder, " \xC2\xBB");
        side.align = DRAW_RIGHT;
        draw_text(canvas, side, (Point){228, 175}, text);
    }
}

static uint32_t noise_hash(int x, int y, uint32_t frame)
{
    uint32_t value = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ frame * 83492791u;
    value ^= value >> 13;
    value *= 0x5BD1E995u;
    return value ^ value >> 15;
}

static void draw_noise(Canvas *canvas, Point centre, int radius, uint32_t clarity, TunerLook look)
{
    uint8_t alpha = (uint8_t)((BAND_ONE - clarity) * 242 / BAND_ONE);
    uint32_t frame = look.now_ms / NOISE_FRAME_MS;
    int top = centre.y - radius > canvas->clip.y ? centre.y - radius : canvas->clip.y;
    int bottom = canvas->clip.y + canvas->clip.height;
    bottom = centre.y + radius < bottom ? centre.y + radius : bottom - 1;
    for (int y = top; y <= bottom; y++) {
        for (int x = centre.x - radius; x <= centre.x + radius; x++) {
            int dx = x - centre.x;
            int dy = y - centre.y;
            if (dx * dx + dy * dy > radius * radius) {
                continue;
            }
            uint8_t level = (uint8_t)(noise_hash(x / 2, y / 2, frame) >> 24);
            Color grain = draw_fade(look.palette->bg, look.palette->mute, level);
            canvas_blend_pixel(canvas, (Point){x, y}, grain, draw_alpha(alpha));
        }
    }
}

static void draw_card_ring(Canvas *canvas, const TunerSong *song, uint32_t clarity, TunerLook look)
{
    const Palette *palette = look.palette;
    uint8_t alpha = alpha_of(clarity < 200 ? 200 : clarity);
    int played = song->duration_ms > 0
                     ? (int)((uint64_t)song->offset_ms * CARD_BARS / song->duration_ms)
                     : -1;
    RingStyle ring = {.inner_radius = CARD_RADIUS + 3,
                      .bars = CARD_BARS,
                      .length = 10,
                      .played_bars = played,
                      .ring = &song->ring,
                      .played = draw_fade(palette->bg, palette->ink, alpha),
                      .unplayed = draw_fade(palette->bg, palette->faint, alpha),
                      .playhead = draw_fade(palette->bg, palette->acc, alpha)};
    cover_ring_draw(canvas, (Point){CARD_X, CARD_Y}, ring);
}

static void draw_card(Canvas *canvas, const Station *station, uint32_t clarity, TunerLook look)
{
    const Palette *palette = look.palette;
    const TunerSong *song = look.song;
    bool known = song != NULL && song->valid;
    CoverArt art = known ? song->art : (CoverArt){.placeholder = palette->faint};
    cover_draw(canvas, art, (Point){CARD_X, CARD_Y}, CARD_RADIUS, palette->bg);
    if (clarity < BAND_ONE) {
        draw_noise(canvas, (Point){CARD_X, CARD_Y}, CARD_RADIUS, clarity, look);
    }
    if (known) {
        draw_card_ring(canvas, song, clarity, look);
    }
    DrawText title = {.font = &FONT_FOSIOS_MEDIUM_15, .color = palette->ink, .max_width = 146};
    DrawText detail = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute, .max_width = 146};
    char line[2 * TUNER_TEXT_BYTES];
    StringBuilder builder = string_builder_make(line, sizeof line);
    if (clarity < TUNER_STATIC || !known) {
        draw_text(canvas, title, (Point){82, CARD_Y - 4}, known ? "Static" : "Tuning");
        string_builder_append(&builder, "Nearest is ");
        string_builder_append(&builder, station->name);
        draw_text(canvas, detail, (Point){82, CARD_Y + 13}, line);
        return;
    }
    title.color = draw_fade(palette->bg, palette->ink, alpha_of(clarity));
    draw_text(canvas, title, (Point){82, CARD_Y - 4}, song->title);
    char joined[12];
    chrome_minutes_seconds(joined, song->offset_ms);
    string_builder_append(&builder, song->artist);
    string_builder_append(&builder, " \xC2\xB7 joined ");
    string_builder_append(&builder, joined);
    string_builder_append(&builder, " in");
    detail.color = draw_fade(palette->bg, palette->mute, alpha_of(clarity));
    draw_text(canvas, detail, (Point){82, CARD_Y + 13}, line);
}

static void draw_arc_ticks(Canvas *canvas, const Tuner *tuner, const Palette *palette)
{
    DrawPolar outer = {CENTRE_X, ARC_Y, ARC_RADIUS};
    draw_arc(canvas, outer, -ARC_HALF, ARC_HALF, palette->faint);
    int32_t turned = (int32_t)((int64_t)tuner->shown * ARC_TICK / BAND_ONE);
    int32_t first = (-ARC_TICKS_SHOWN + turned) / ARC_TICK - 1;
    for (int32_t tick = first; tick <= first + 2 * ARC_TICKS_SHOWN / ARC_TICK + 2; tick++) {
        int angle = (int)(tick * ARC_TICK - turned);
        if (angle < -ARC_TICKS_SHOWN || angle > ARC_TICKS_SHOWN) {
            continue;
        }
        int length = tick % ARC_MAJOR_EVERY == 0 ? 8 : 4;
        DrawPolar inner = {CENTRE_X, ARC_Y, ARC_RADIUS - length};
        draw_line(canvas, draw_polar_point(outer, angle), draw_polar_point(inner, angle),
                  palette->mute);
    }
    canvas_fill_rect(canvas, (Rect){CENTRE_X - 1, 284, 2, 10}, palette->acc);
}

static void draw_empty(Canvas *canvas, TunerLook look)
{
    DrawText style = {
        .font = &FONT_FOSIOS_REGULAR_11, .color = look.palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, style, (Point){120, 150}, "No stations yet");
    draw_text(canvas, style, (Point){120, 168}, "A station needs an hour of music");
}

void tuner_draw(Canvas *canvas, const Tuner *tuner, TunerLook look)
{
    const Palette *palette = look.palette;
    canvas_clear(canvas, palette->bg);
    int nearest = tuner_nearest(tuner);
    uint32_t clarity = tuner_clarity(tuner);
    const Station *station = band_station(look.band, nearest);
    if (station == NULL) {
        chrome_status(canvas, palette, "RADIO", look.battery_percent);
        draw_empty(canvas, look);
        return;
    }
    chrome_status(canvas, palette,
                  clarity > TUNER_ON_AIR ? "RADIO \xC2\xB7 ON AIR" : "RADIO \xC2\xB7 TUNING",
                  look.battery_percent);
    draw_heading(canvas, station, clarity, look);
    draw_ticks(canvas, tuner, palette);
    draw_names(canvas, tuner, nearest, clarity, look);
    draw_needle(canvas, palette);
    draw_neighbours(canvas, nearest, look);
    const TunerSong *song = look.song;
    TunerLook card = look;
    card.song = song != NULL && song->station == nearest ? song : NULL;
    draw_card(canvas, station, clarity, card);
    DrawText hint = {.font = &FONT_FOSIOS_REGULAR_10, .color = palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, hint, (Point){120, 262},
              clarity > TUNER_ON_AIR ? "OK TUNES IN \xC2\xB7 HOLD OK FOR HOME"
                                     : "OK SNAPS TO THE NEAREST STATION");
    draw_arc_ticks(canvas, tuner, palette);
}
