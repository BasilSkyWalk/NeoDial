#include "fosios/playlists.h"

#include "core/string_builder.h"
#include "fosios/chrome.h"
#include "fosios/cover.h"
#include "fosios/draw.h"
#include "fosios/fonts.h"
#include "fosios/motion.h"
#include "fosios/tracklist.h"

enum {
    SCREEN_WIDTH = 240,
    BAND_Y = 120,
    BAND_HEIGHT = 44,
    PITCH = 48,
    LIST_TOP = 26,
    LIST_BOTTOM = 276
};

uint32_t playlists_count(const Library *library)
{
    return catalog_count(library, browse_root_query(BROWSE_PLAYLISTS));
}

void playlists_open(Playlists *screen, const Library *library, const AlbumColors *colors,
                    int selected)
{
    pointer_list_init(&screen->list, (int)playlists_count(library), selected);
    screen->window_first = -PLAYLISTS_WINDOW;
    playlists_prepare(screen, library, colors);
}

static Color first_album_color(const Library *library, const AlbumColors *colors,
                               BrowseQuery tracks, uint16_t playlist)
{
    Color color = cover_placeholder_color(0x9E3779B9u ^ playlist);
    uint16_t track;
    LibraryTrack record;
    if (catalog_index_at(library, tracks, 0, &track) &&
        library_read_track(library, track, &record)) {
        (void)album_colors_get(colors, record.album, &color);
    }
    return color;
}

static void fill_row(PlaylistRow *row, const Library *library, const AlbumColors *colors,
                     uint16_t playlist)
{
    LibraryGroup group;
    row->index = playlist;
    row->name[0] = '\0';
    if (library_read_group(library, LIBRARY_PLAYLISTS, playlist, &group)) {
        catalog_string(library, group.name, row->name, sizeof row->name);
    }
    BrowseQuery tracks = tracklist_playlist_query(playlist);
    row->songs = catalog_count(library, tracks);
    row->minutes = tracklist_minutes(library, tracks, row->songs);
    row->color = first_album_color(library, colors, tracks, playlist);
}

bool playlists_read_row(const Library *library, const AlbumColors *colors, uint32_t position,
                        PlaylistRow *row)
{
    uint16_t playlist = 0;
    row->valid =
        catalog_index_at(library, browse_root_query(BROWSE_PLAYLISTS), position, &playlist);
    if (row->valid) {
        fill_row(row, library, colors, playlist);
    }
    return row->valid;
}

void playlists_prepare(Playlists *screen, const Library *library, const AlbumColors *colors)
{
    int first = screen->list.selected - PLAYLISTS_ABOVE;
    if (first == screen->window_first) {
        return;
    }
    screen->window_first = first;
    BrowseQuery root = browse_root_query(BROWSE_PLAYLISTS);
    for (int slot = 0; slot < PLAYLISTS_WINDOW; slot++) {
        PlaylistRow *row = &screen->rows[slot];
        uint16_t playlist = 0;
        int position = first + slot;
        row->valid = position >= 0 && position < screen->list.count &&
                     catalog_index_at(library, root, (uint32_t)position, &playlist);
        if (row->valid) {
            fill_row(row, library, colors, playlist);
        }
    }
}

bool playlists_selected(const Playlists *screen, uint16_t *playlist)
{
    const PlaylistRow *row = &screen->rows[screen->list.selected - screen->window_first];
    if (screen->list.count == 0 || !row->valid) {
        return false;
    }
    *playlist = row->index;
    return true;
}

static void draw_row(Canvas *canvas, const Playlists *screen, int index, const Palette *palette)
{
    int slot = index - screen->window_first;
    if (slot < 0 || slot >= PLAYLISTS_WINDOW || !screen->rows[slot].valid) {
        return;
    }
    const PlaylistRow *row = &screen->rows[slot];
    int32_t distance = pointer_list_offset(&screen->list, index);
    int top = BAND_Y + (int)(distance * PITCH / MOTION_ONE);
    bool on = distance > -500 && distance < 500;
    canvas_fill_rect(canvas, (Rect){14, top + 8, 4, 28}, row->color);
    DrawText name = {.font = &FONT_FOSIOS_MEDIUM_15,
                     .color = on ? palette->sel_ink : palette->ink,
                     .max_width = 190};
    draw_text(canvas, name, (Point){28, top + 22}, row->name);
    char detail[32];
    StringBuilder builder = string_builder_make(detail, sizeof detail);
    string_builder_append_unsigned(&builder, row->songs);
    string_builder_append(&builder, " SONGS \xC2\xB7 ");
    string_builder_append_unsigned(&builder, row->minutes);
    string_builder_append(&builder, " MIN");
    DrawText small = {.font = &FONT_FOSIOS_REGULAR_10,
                      .color = on ? palette->sel_mute : palette->mute};
    draw_text(canvas, small, (Point){28, top + 36}, detail);
}

void playlists_draw(Canvas *canvas, const Playlists *screen, const Palette *palette,
                    int battery_percent)
{
    canvas_clear(canvas, palette->bg);
    char label[24];
    StringBuilder builder = string_builder_make(label, sizeof label);
    string_builder_append(&builder, "PLAYLISTS \xC2\xB7 ");
    string_builder_append_unsigned(&builder, (uint32_t)screen->list.count);
    chrome_status(canvas, palette, label, battery_percent);
    canvas_fill_rect(canvas, (Rect){0, BAND_Y, SCREEN_WIDTH, BAND_HEIGHT}, palette->sel_bg);
    Canvas rows = canvas_clipped(canvas, (Rect){0, LIST_TOP, SCREEN_WIDTH, LIST_BOTTOM - LIST_TOP});
    for (int index = screen->window_first; index < screen->window_first + PLAYLISTS_WINDOW;
         index++) {
        draw_row(&rows, screen, index, palette);
    }
    draw_pointer_right(canvas, (Point){7, BAND_Y + 22}, 7, palette->acc);
    DrawText note = {.font = &FONT_FOSIOS_REGULAR_10, .color = palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, note, (Point){SCREEN_WIDTH / 2, 292}, "FROM .M3U FILES ON THE CARD");
    draw_text(canvas, note, (Point){SCREEN_WIDTH / 2, 306}, "OK OPENS \xC2\xB7 HOLD OK FOR HOME");
}
