#include "fosios/tracklist.h"

#include "core/string_builder.h"
#include "fonts/fonts.h"
#include "fosios/chrome.h"
#include "fosios/draw.h"
#include "fosios/fonts.h"
#include "fosios/motion.h"

enum {
    SCREEN_WIDTH = 240,
    BAND_Y = 150,
    BAND_HEIGHT = 36,
    PITCH = 38,
    LIST_TOP = 108,
    LIST_BOTTOM = 292
};

BrowseQuery tracklist_album_query(uint16_t album)
{
    return (BrowseQuery){.kind = BROWSE_ALBUM_TRACKS,
                         .group = LIBRARY_ARTISTS,
                         .subject = album,
                         .artist = LIBRARY_NONE};
}

BrowseQuery tracklist_playlist_query(uint16_t playlist)
{
    return (BrowseQuery){.kind = BROWSE_PLAYLIST_TRACKS,
                         .group = LIBRARY_PLAYLISTS,
                         .subject = playlist,
                         .artist = LIBRARY_NONE};
}

uint32_t tracklist_minutes(const Library *library, BrowseQuery query, uint32_t count)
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
    uint32_t count = (uint32_t)list->list.count;
    StringBuilder builder = string_builder_make(list->summary, sizeof list->summary);
    string_builder_append_unsigned(&builder, count);
    string_builder_append(&builder, count == 1 ? " TRACK \xC2\xB7 " : " TRACKS \xC2\xB7 ");
    string_builder_append_unsigned(&builder, tracklist_minutes(library, list->query, count));
    string_builder_append(&builder, " MIN");
}

static void open_query(TrackList *list, const Library *library, BrowseQuery query)
{
    list->query = query;
    pointer_list_init(&list->list, (int)catalog_count(library, query), 0);
    list->window_first = -TRACKLIST_WINDOW;
    summarise(list, library);
    tracklist_prepare(list, library);
}

void tracklist_open_album(TrackList *list, const Library *library, uint16_t album)
{
    CatalogAlbum record = {.title = ""};
    *list = (TrackList){.playlist = false, .cover_album = album};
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

void tracklist_open_playlist(TrackList *list, const Library *library, uint16_t playlist)
{
    LibraryGroup group;
    *list = (TrackList){.playlist = true};
    if (library_read_group(library, LIBRARY_PLAYLISTS, playlist, &group)) {
        catalog_string(library, group.name, list->title, sizeof list->title);
    }
    StringBuilder detail = string_builder_make(list->detail, sizeof list->detail);
    string_builder_append(&detail, "Playlist \xC2\xB7 in your order");
    open_query(list, library, tracklist_playlist_query(playlist));
    if (list->rows[TRACKLIST_ABOVE].valid) {
        list->cover_album = list->rows[TRACKLIST_ABOVE].track.album;
    }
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
        int position = first + slot;
        row->valid = position >= 0 && position < list->list.count &&
                     catalog_index_at(library, list->query, (uint32_t)position, &track) &&
                     catalog_track(library, track, &row->track);
    }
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
    if (slot < 0 || slot >= TRACKLIST_WINDOW || !list->rows[slot].valid) {
        return;
    }
    const CatalogTrack *track = &list->rows[slot].track;
    const Palette *palette = look.palette;
    int32_t distance = pointer_list_offset(&list->list, index);
    int top = BAND_Y + (int)(distance * PITCH / MOTION_ONE);
    bool on = distance > -500 && distance < 500;
    char number[6];
    char length[12];
    number_text(number, index + 1);
    chrome_minutes_seconds(length, track->duration_ms);
    DrawText small = {.font = &FONT_FOSIOS_REGULAR_10,
                      .color = on ? palette->sel_mute : palette->mute};
    draw_text(canvas, small, (Point){14, top + 23}, number);
    DrawText title = {.font = &FONT_INTER_REGULAR_12,
                      .color = on ? palette->sel_ink : palette->ink,
                      .max_width = 138};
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
    cover_draw(canvas, look.cover, (Point){36, 66}, 22, palette->bg);
    DrawText title = {.font = &FONT_FOSIOS_MEDIUM_15, .color = palette->ink, .max_width = 150};
    draw_text(canvas, title, (Point){74, 60}, list->title);
    DrawText detail = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute, .max_width = 150};
    draw_text(canvas, detail, (Point){74, 76}, list->detail);
    DrawText summary = {.font = &FONT_FOSIOS_REGULAR_10, .color = palette->mute, .max_width = 150};
    draw_text(canvas, summary, (Point){74, 91}, list->summary);
}

void tracklist_draw(Canvas *canvas, const TrackList *list, TrackListLook look)
{
    const Palette *palette = look.palette;
    canvas_clear(canvas, palette->bg);
    char label[32];
    StringBuilder builder = string_builder_make(label, sizeof label);
    string_builder_append(&builder, list->playlist ? "PLAYLIST \xC2\xB7 " : "ALBUM \xC2\xB7 ");
    string_builder_append_unsigned(&builder, (uint32_t)list->list.count);
    string_builder_append(&builder, list->list.count == 1 ? " TRACK" : " TRACKS");
    chrome_status(canvas, palette, label, look.battery_percent);
    draw_header(canvas, list, look);
    canvas_fill_rect(canvas, (Rect){0, BAND_Y, SCREEN_WIDTH, BAND_HEIGHT}, palette->sel_bg);
    Canvas rows = canvas_clipped(canvas, (Rect){0, LIST_TOP, SCREEN_WIDTH, LIST_BOTTOM - LIST_TOP});
    for (int index = list->window_first; index < list->window_first + TRACKLIST_WINDOW; index++) {
        draw_row(&rows, list, index, look);
    }
    draw_pointer_right(canvas, (Point){7, BAND_Y + 18}, 7, palette->acc);
    DrawText hint = {.font = &FONT_FOSIOS_REGULAR_10, .color = palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, hint, (Point){SCREEN_WIDTH / 2, 306},
              "OK PLAYS FROM HERE \xC2\xB7 HOLD OK FOR HOME");
}
