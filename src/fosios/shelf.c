#include "fosios/shelf.h"

#include "core/string_builder.h"
#include "fosios/chrome.h"
#include "fosios/draw.h"
#include "fosios/fonts.h"
#include "fosios/motion.h"

enum {
    SCREEN_WIDTH = 240,
    POINTER_Y = 124,
    SPINE = 22,
    PITCH = 24,
    OPENING = 44,
    TOP = 26,
    BOTTOM = 320,
    LETTER_PITCH = 24,
    BAND_HEIGHT = 66
};

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

int shelf_letter_of(const char *title)
{
    char first = title[0];
    if (first >= 'a' && first <= 'z') {
        first = (char)(first - 32);
    }
    return first >= 'A' && first <= 'Z' ? first - 'A' : 0;
}

static void mark_letters(Shelf *shelf, const Library *library)
{
    uint32_t count = (uint32_t)shelf->list.count;
    shelf->letters_present = 0;
    for (uint32_t position = 0; position < count; position++) {
        uint16_t album;
        CatalogAlbum record;
        if (catalog_index_at(library, shelf->query, position, &album) &&
            catalog_album(library, album, &record)) {
            shelf->letters_present |= 1u << shelf_letter_of(record.title);
        }
    }
}

void shelf_open(Shelf *shelf, const Library *library, const AlbumColors *colors, int selected)
{
    shelf->query = browse_root_query(BROWSE_ALBUMS);
    pointer_list_init(&shelf->list, (int)catalog_count(library, shelf->query), selected);
    shelf->window_first = -SHELF_WINDOW;
    shelf->letters_until_ms = 0;
    mark_letters(shelf, library);
    shelf_prepare(shelf, library, colors);
    shelf->letter_position =
        shelf_letter_of(shelf->spines[SHELF_WINDOW_ABOVE].album.title) * MOTION_ONE;
}

void shelf_turn(Shelf *shelf, int direction, bool fast, uint32_t now_ms)
{
    pointer_list_turn(&shelf->list, fast ? 2 * direction : direction);
    if (fast) {
        shelf->letters_until_ms = now_ms + SHELF_LETTERS_MS;
    }
}

static const ShelfSpine *spine_at(const Shelf *shelf, int index)
{
    int slot = index - shelf->window_first;
    if (slot < 0 || slot >= SHELF_WINDOW || !shelf->spines[slot].valid) {
        return NULL;
    }
    return &shelf->spines[slot];
}

void shelf_update(Shelf *shelf, uint32_t fraction)
{
    pointer_list_update(&shelf->list, fraction);
    const ShelfSpine *spine = spine_at(shelf, shelf->list.selected);
    if (spine != NULL) {
        int32_t target = shelf_letter_of(spine->album.title) * MOTION_ONE;
        shelf->letter_position = motion_approach(shelf->letter_position, target, fraction);
    }
}

void shelf_prepare(Shelf *shelf, const Library *library, const AlbumColors *colors)
{
    int first = shelf->list.selected - SHELF_WINDOW_ABOVE;
    if (first == shelf->window_first) {
        return;
    }
    shelf->window_first = first;
    for (int slot = 0; slot < SHELF_WINDOW; slot++) {
        ShelfSpine *spine = &shelf->spines[slot];
        uint16_t album = 0;
        int position = first + slot;
        spine->valid = position >= 0 && position < shelf->list.count &&
                       catalog_index_at(library, shelf->query, (uint32_t)position, &album) &&
                       catalog_album(library, album, &spine->album);
        spine->color = cover_placeholder_color(album * 2654435761u);
        (void)album_colors_get(colors, album, &spine->color);
    }
}

bool shelf_selected_album(const Shelf *shelf, uint16_t *album)
{
    const ShelfSpine *spine = spine_at(shelf, shelf->list.selected);
    if (spine == NULL) {
        return false;
    }
    *album = spine->album.index;
    return true;
}

bool shelf_animating(const Shelf *shelf, uint32_t now_ms)
{
    return shelf->list.position != shelf->list.selected * MOTION_ONE ||
           now_ms < shelf->letters_until_ms + 50;
}

static int openness(int32_t distance)
{
    int32_t away = distance < 0 ? -distance : distance;
    return away >= MOTION_ONE ? 0 : (int)(MOTION_ONE - away);
}

static int spine_top(int32_t distance)
{
    int32_t shift = distance > 0 ? (distance < MOTION_ONE ? distance : MOTION_ONE) : 0;
    return POINTER_Y + (int)(distance * PITCH / MOTION_ONE) + (int)(shift * OPENING / MOTION_ONE);
}

static Color text_on(Color background)
{
    return color_luminance(background) > 140 ? COLOR_RGB(0x1C, 0x1B, 0x19)
                                             : COLOR_RGB(0xEC, 0xE8, 0xDF);
}

static void uppercase(const char *text, char *out, size_t capacity)
{
    StringBuilder builder = string_builder_make(out, capacity);
    for (; *text != '\0'; text++) {
        char value = *text;
        string_builder_append_char(&builder,
                                   value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
    }
}

static void draw_closed(Canvas *canvas, const ShelfSpine *spine, int top, uint8_t alpha)
{
    Color ink = draw_fade(spine->color, text_on(spine->color), alpha);
    DrawText title = {.font = &FONT_FOSIOS_REGULAR_11, .color = ink, .max_width = 130};
    draw_text(canvas, title, (Point){10, top + 15}, spine->album.title);
    char artist[CATALOG_TEXT_BYTES];
    uppercase(spine->album.artist, artist, sizeof artist);
    DrawText right = {
        .font = &FONT_FOSIOS_REGULAR_10, .color = ink, .align = DRAW_RIGHT, .max_width = 90};
    draw_text(canvas, right, (Point){230, top + 15}, artist);
}

static void draw_open(Canvas *canvas, const ShelfSpine *spine, int top, ShelfLook look,
                      uint8_t alpha)
{
    const Palette *palette = look.palette;
    if (alpha > 200) {
        cover_draw(canvas, look.cover, (Point){38, top + 33}, 20, palette->sel_bg);
    }
    DrawText title = {.font = &FONT_FOSIOS_MEDIUM_15,
                      .color = draw_fade(palette->sel_bg, palette->sel_ink, alpha),
                      .max_width = 150};
    draw_text(canvas, title, (Point){76, top + 30}, spine->album.title);
    char year[8] = "";
    if (spine->album.year != 0) {
        StringBuilder builder = string_builder_make(year, sizeof year);
        string_builder_append_unsigned(&builder, spine->album.year);
    }
    char detail[CATALOG_TEXT_BYTES];
    catalog_join(detail, sizeof detail, spine->album.artist, year);
    DrawText line = {.font = &FONT_FOSIOS_REGULAR_11,
                     .color = draw_fade(palette->sel_bg, palette->sel_mute, alpha),
                     .max_width = 150};
    draw_text(canvas, line, (Point){76, top + 47}, detail);
}

static void draw_spine(Canvas *canvas, const Shelf *shelf, int index, ShelfLook look)
{
    const ShelfSpine *spine = spine_at(shelf, index);
    int32_t distance = pointer_list_offset(&shelf->list, index);
    int open = openness(distance);
    int top = spine_top(distance);
    int height = SPINE + OPENING * open / MOTION_ONE;
    if (spine == NULL || top > BOTTOM || top + height < TOP) {
        return;
    }
    Canvas clipped = canvas_clipped(canvas, (Rect){0, top < TOP ? TOP : top, SCREEN_WIDTH, height});
    uint8_t alpha = (uint8_t)(open * 255 / MOTION_ONE);
    Color fill = draw_fade(spine->color, look.palette->sel_bg, alpha);
    canvas_fill_rect(&clipped, (Rect){0, top, SCREEN_WIDTH, height}, fill);
    if (alpha < 255) {
        draw_closed(&clipped, spine, top, (uint8_t)(255 - alpha));
    }
    if (alpha > 0) {
        draw_open(&clipped, spine, top, look, alpha);
    }
}

static void draw_letters(Canvas *canvas, const Shelf *shelf, const Palette *palette)
{
    canvas_fill_rect(canvas, (Rect){0, POINTER_Y, SCREEN_WIDTH, BAND_HEIGHT}, palette->sel_bg);
    for (int letter = 0; letter < SHELF_LETTER_COUNT; letter++) {
        int32_t distance = letter * MOTION_ONE - shelf->letter_position;
        int x = SCREEN_WIDTH / 2 + (int)(distance * LETTER_PITCH / MOTION_ONE);
        if (x < -12 || x > SCREEN_WIDTH + 12) {
            continue;
        }
        bool near = distance > -500 && distance < 500;
        bool present = (shelf->letters_present >> letter & 1u) != 0;
        char text[2] = {LETTERS[letter], '\0'};
        DrawText style = {.font = near ? &FONT_FOSIOS_MEDIUM_24 : &FONT_FOSIOS_MEDIUM_15,
                          .color = present ? palette->sel_ink : palette->sel_mute,
                          .align = DRAW_CENTER};
        draw_text(canvas, style, (Point){x, POINTER_Y + 42}, text);
    }
    draw_pointer_down(canvas, (Point){120, POINTER_Y + 12}, 6, palette->acc);
}

void shelf_draw(Canvas *canvas, const Shelf *shelf, ShelfLook look)
{
    const Palette *palette = look.palette;
    canvas_clear(canvas, palette->bg);
    char label[40];
    StringBuilder builder = string_builder_make(label, sizeof label);
    string_builder_append(&builder, "SHELF \xC2\xB7 A\xE2\x80\x93Z \xC2\xB7 ");
    string_builder_append_unsigned(&builder, (uint32_t)shelf->list.count);
    string_builder_append(&builder, " ALBUMS");
    chrome_status(canvas, palette, label, look.battery_percent);
    Canvas below = canvas_clipped(canvas, (Rect){0, TOP, SCREEN_WIDTH, BOTTOM - TOP});
    for (int index = shelf->window_first; index < shelf->window_first + SHELF_WINDOW; index++) {
        draw_spine(&below, shelf, index, look);
    }
    draw_pointer_right(canvas, (Point){7, POINTER_Y + 33}, 7, palette->acc);
    if (look.now_ms < shelf->letters_until_ms) {
        draw_letters(canvas, shelf, palette);
    }
}
