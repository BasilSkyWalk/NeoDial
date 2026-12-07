#include "neodial/tracklist.h"

#include "core/string_builder.h"
#include "fonts/fonts.h"
#include "neodial/chrome.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/motion.h"

enum {
    SCREEN_WIDTH = 240,
    BAND_Y = 150,
    BAND_HEIGHT = 36,
    PITCH = 38,
    LIST_TOP = 108,
    LIST_BOTTOM = 292,
    BACK_ROWS = 1
};

static const char BACK[] = "\xE2\x80\xB9 Back";

BrowseQuery tracklist_album_query(uint16_t album)
{
    return (BrowseQuery){.kind = BROWSE_ALBUM_TRACKS,
                         .group = LIBRARY_ARTISTS,
                         .subject = album,
                         .artist = LIBRARY_NONE};
}

static uint32_t tracklist_minutes(const Library *library, BrowseQuery query, uint32_t count)
{
    uint64_t total_ms = 0;
    uint32_t summed = count < TRACKLIST_MOST_SUMMED ? count : TRACKLIST_MOST_SUMMED;
    for (uint32_t position = 0; position < summed; position++) {
        uint16_t track;
        LibraryTrack record;
        if (catalog_index_at(library, query, position, &track) &&
            library_read_track(library, track, &record)) {
            total_ms += record.duration_ms;
        }
    }
    return (uint32_t)((total_ms + 30000) / 60000);
}

static void summarise(TrackList *list, const Library *library)
{
    uint32_t count = (uint32_t)list->tracks;
    StringBuilder builder = string_builder_make(list->summary, sizeof list->summary);
    string_builder_append_unsigned(&builder, count);
    string_builder_append(&builder, count == 1 ? " TRACK \xC2\xB7 " : " TRACKS \xC2\xB7 ");
    string_builder_append_unsigned(&builder, tracklist_minutes(library, list->query, count));
    string_builder_append(&builder, " MIN");
}

static void open_query(TrackList *list, const Library *library, BrowseQuery query)
{
    list->query = query;
    list->tracks = (int)catalog_count(library, query);
    pointer_list_init(&list->list, list->tracks + BACK_ROWS, list->tracks > 0 ? BACK_ROWS : 0);
    list->window_first = -TRACKLIST_WINDOW;
    summarise(list, library);
    tracklist_prepare(list, library);
}

void tracklist_open_album(TrackList *list, const Library *library, uint16_t album)
{
    CatalogAlbum record = {.title = ""};
    *list = (TrackList){.cover_album = album};
    if (catalog_album(library, album, &record)) {
        StringBuilder title = string_builder_make(list->title, sizeof list->title);
        string_builder_append(&title, record.title);
        char year[8] = "";
        if (record.year != 0) {
            StringBuilder digits = string_builder_make(year, sizeof year);
            string_builder_append_unsigned(&digits, record.year);
        }
        catalog_join(list->detail, sizeof list->detail, record.artist, year);
    }
    open_query(list, library, tracklist_album_query(album));
}

void tracklist_prepare(TrackList *list, const Library *library)
{
    int first = list->list.selected - TRACKLIST_ABOVE;
    if (first == list->window_first) {
        return;
    }
    list->window_first = first;
    for (int slot = 0; slot < TRACKLIST_WINDOW; slot++) {
        TrackRow *row = &list->rows[slot];
        uint16_t track = 0;
        int position = first + slot - BACK_ROWS;
        row->valid = position >= 0 && position < list->tracks &&
                     catalog_index_at(library, list->query, (uint32_t)position, &track) &&
                     catalog_track(library, track, &row->track);
    }
}

bool tracklist_on_back(const TrackList *list)
{
    return list->list.selected < BACK_ROWS;
}

uint32_t tracklist_track_position(const TrackList *list)
{
    return (uint32_t)(list->list.selected - BACK_ROWS);
}

static void number_text(char *text, int number)
{
    StringBuilder builder = string_builder_make(text, 6);
    if (number < 10) {
        string_builder_append_char(&builder, '0');
    }
    string_builder_append_unsigned(&builder, (uint32_t)number);
}

static void draw_row(Canvas *canvas, const TrackList *list, int index, TrackListLook look)
{
    int slot = index - list->window_first;
    bool back = index == 0;
    if (!back && !list->rows[slot].valid) {
        return;
    }
    const Palette *palette = look.palette;
    int32_t distance = pointer_list_offset(&list->list, index);
    int top = BAND_Y + (int)(distance * PITCH / MOTION_ONE);
    bool on = distance > -500 && distance < 500;
    DrawText title = {.font = &FONT_INTER_REGULAR_12,
                      .color = on ? palette->sel_ink : palette->ink,
                      .max_width = 138};
    if (back) {
        draw_text(canvas, title, (Point){40, top + 23}, BACK);
        return;
    }
    const CatalogTrack *track = &list->rows[slot].track;
    char number[6];
    char length[12];
    number_text(number, index + 1 - BACK_ROWS);
    chrome_minutes_seconds(length, track->duration_ms);
    DrawText small = {.font = &FONT_NEODIAL_REGULAR_11,
                      .color = on ? palette->sel_mute : palette->mute};
    draw_text(canvas, small, (Point){14, top + 23}, number);
    draw_text(canvas, title, (Point){40, top + 23}, track->title);
    small.align = DRAW_RIGHT;
    draw_text(canvas, small, (Point){226, top + 23}, length);
    if (track->index == look.playing_track) {
        draw_disc(canvas, (Point){32, top + 19}, 5, palette->acc);
    }
}

static void draw_header(Canvas *canvas, const TrackList *list, TrackListLook look)
{
    const Palette *palette = look.palette;
    cover_draw(canvas, look.cover, (Point){36, 66}, 44);
    DrawText title = {.font = &FONT_NEODIAL_MEDIUM_15, .color = palette->ink, .max_width = 150};
    draw_text(canvas, title, (Point){74, 60}, list->title);
    DrawText detail = {.font = &FONT_NEODIAL_REGULAR_12, .color = palette->mute, .max_width = 150};
    draw_text(canvas, detail, (Point){74, 76}, list->detail);
    DrawText summary = {.font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute, .max_width = 150};
    draw_text(canvas, summary, (Point){74, 91}, list->summary);
}

void tracklist_draw(Canvas *canvas, const TrackList *list, TrackListLook look)
{
    const Palette *palette = look.palette;
    canvas_clear(canvas, palette->bg);
    char label[32];
    StringBuilder builder = string_builder_make(label, sizeof label);
    string_builder_append(&builder, "ALBUM \xC2\xB7 ");
    string_builder_append_unsigned(&builder, (uint32_t)list->tracks);
    string_builder_append(&builder, list->tracks == 1 ? " TRACK" : " TRACKS");
    chrome_status(canvas, palette, label, look.battery_percent);
    draw_header(canvas, list, look);
    canvas_fill_rect(canvas, (Rect){0, BAND_Y, SCREEN_WIDTH, BAND_HEIGHT}, palette->sel_bg);
    Canvas rows = canvas_clipped(canvas, (Rect){0, LIST_TOP, SCREEN_WIDTH, LIST_BOTTOM - LIST_TOP});
    for (int index = list->window_first; index < list->window_first + TRACKLIST_WINDOW; index++) {
        draw_row(&rows, list, index, look);
    }
    draw_pointer_right(canvas, (Point){7, BAND_Y + 18}, 7, palette->acc);
    DrawText hint = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, hint, (Point){SCREEN_WIDTH / 2, 306},
              tracklist_on_back(list) ? "OK GOES BACK \xC2\xB7 HOLD OK FOR HOME"
                                      : "OK PLAYS \xC2\xB7 HOLD OK FOR HOME");
}
