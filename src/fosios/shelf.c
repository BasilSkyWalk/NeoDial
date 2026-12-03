#include "fosios/shelf.h"

#include "core/string_builder.h"
#include "fosios/chrome.h"
#include "fosios/draw.h"
#include "fosios/fonts.h"
#include "fosios/motion.h"
#include "gfx/image.h"

enum {
    SCREEN_WIDTH = 240,
    POINTER_Y = 50,
    SPINE = 22,
    PITCH = 24,
    OPENING = 154,
    TOP = 26,
    BOTTOM = 320,
    LETTER_PITCH = 24,
    BAND_HEIGHT = 66,
    HINGE = 9,
    COVER = 112,
    CASE_LEFT = (SCREEN_WIDTH - HINGE - COVER) / 2,
    COVER_TOP = 8,
    TURN = 12,
    EDGE_TURN = 56,
    REFLECTION = 14,
    TITLE_Y = 152,
    DETAIL_Y = 169,
    POINTER_MID = POINTER_Y + COVER_TOP + COVER / 2,
    LETTERS_TOP = POINTER_MID - BAND_HEIGHT / 2,
    TEXT_LEFT = 16,
    RIDGE_FIRST = 3,
    RIDGE_SECOND = 6,
    TEXT_GONE = MOTION_ONE / 3,
    DARK_BAND = 128
};

static const Color WHITE = COLOR_RGB(0xFF, 0xFF, 0xFF);
static const Color BLACK = COLOR_RGB(0x00, 0x00, 0x00);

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

static uint8_t fade_of(int amount, int whole)
{
    return (uint8_t)(amount * DRAW_OPAQUE / whole);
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
    DrawText title = {.font = &FONT_FOSIOS_REGULAR_11, .color = ink, .max_width = 124};
    draw_text(canvas, title, (Point){TEXT_LEFT, top + 15}, spine->album.title);
    char artist[CATALOG_TEXT_BYTES];
    uppercase(spine->album.artist, artist, sizeof artist);
    DrawText right = {
        .font = &FONT_FOSIOS_REGULAR_10, .color = ink, .align = DRAW_RIGHT, .max_width = 90};
    draw_text(canvas, right, (Point){230, top + 15}, artist);
}

static void draw_case(Canvas *canvas, ShelfLook look, int top, int open)
{
    int width = COVER * open / MOTION_ONE;
    if (width < 2) {
        return;
    }
    int turn = TURN + (EDGE_TURN - TURN) * (MOTION_ONE - open) / MOTION_ONE;
    int left = CASE_LEFT + HINGE;
    int cover_top = top + COVER_TOP;
    Quad face = {.left = left,
                 .width = width,
                 .left_top = cover_top,
                 .left_height = COVER,
                 .right_top = cover_top + turn / 2,
                 .right_height = COVER - turn};
    Color plastic = draw_fade(look.palette->sel_bg, look.palette->sel_ink, 51);
    Quad hinge = {.left = CASE_LEFT,
                  .width = HINGE,
                  .left_top = cover_top - 2,
                  .left_height = COVER + 4,
                  .right_top = cover_top - 1,
                  .right_height = COVER + 2};
    image_fill_quad(canvas, hinge, plastic);
    Color ridge = draw_fade(look.palette->sel_bg, look.palette->sel_ink, 102);
    canvas_fill_rect(canvas, (Rect){CASE_LEFT + RIDGE_FIRST, cover_top + 2, 1, COVER - 4}, ridge);
    canvas_fill_rect(canvas, (Rect){CASE_LEFT + RIDGE_SECOND, cover_top + 2, 1, COVER - 4}, ridge);
    if (look.cover.present) {
        QuadLight light = {COLOR_LIGHT_FULL, (uint16_t)(COLOR_LIGHT_FULL * 3 / 4)};
        image_draw_quad_lit(canvas, look.cover.image, face, light);
        QuadLight shine = {COLOR_LIGHT_FULL / 3, COLOR_LIGHT_FULL / 4};
        if (color_luminance(look.palette->sel_bg) < DARK_BAND) {
            image_draw_reflection(canvas, look.cover.image, face, shine, REFLECTION);
        }
    } else {
        image_fill_quad(canvas, face, look.cover.placeholder);
    }
    int right = left + width - 1;
    draw_line(canvas, (Point){left, cover_top - 1}, (Point){right, cover_top + turn / 2 - 1},
              ridge);
    draw_line(canvas, (Point){left, cover_top + COVER},
              (Point){right, cover_top + turn / 2 + COVER - turn}, plastic);
    draw_line(canvas, (Point){right, cover_top + turn / 2},
              (Point){right, cover_top + turn / 2 + COVER - turn - 1}, plastic);
}

static void draw_open(Canvas *canvas, const ShelfSpine *spine, int top, ShelfLook look, int open)
{
    const Palette *palette = look.palette;
    uint8_t alpha = fade_of(open, MOTION_ONE);
    draw_case(canvas, look, top, open);
    DrawText title = {.font = &FONT_FOSIOS_MEDIUM_15,
                      .color = draw_fade(palette->sel_bg, palette->sel_ink, alpha),
                      .align = DRAW_CENTER,
                      .max_width = 220};
    draw_text(canvas, title, (Point){SCREEN_WIDTH / 2, top + TITLE_Y}, spine->album.title);
    char year[8] = "";
    if (spine->album.year != 0) {
        StringBuilder builder = string_builder_make(year, sizeof year);
        string_builder_append_unsigned(&builder, spine->album.year);
    }
    char detail[CATALOG_TEXT_BYTES];
    catalog_join(detail, sizeof detail, spine->album.artist, year);
    DrawText line = {.font = &FONT_FOSIOS_REGULAR_11,
                     .color = draw_fade(palette->sel_bg, palette->sel_mute, alpha),
                     .align = DRAW_CENTER,
                     .max_width = 220};
    draw_text(canvas, line, (Point){SCREEN_WIDTH / 2, top + DETAIL_Y}, detail);
}

static void draw_case_spine(Canvas *canvas, Color body, int top, int height)
{
    canvas_fill_rect(canvas, (Rect){0, top, SCREEN_WIDTH, height}, body);
    canvas_fill_rect(canvas, (Rect){0, top, SCREEN_WIDTH, 1}, draw_fade(body, WHITE, 68));
    canvas_fill_rect(canvas, (Rect){0, top + height - 1, SCREEN_WIDTH, 1},
                     draw_fade(body, BLACK, 119));
    canvas_fill_rect(canvas, (Rect){0, top + 1, HINGE, height - 2}, draw_fade(body, BLACK, 85));
    Color ridge = draw_fade(body, WHITE, 51);
    canvas_fill_rect(canvas, (Rect){RIDGE_FIRST, top + 3, 1, height - 6}, ridge);
    canvas_fill_rect(canvas, (Rect){RIDGE_SECOND, top + 3, 1, height - 6}, ridge);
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
    Color fill = draw_fade(spine->color, look.palette->sel_bg, fade_of(open, MOTION_ONE));
    if (open < MOTION_ONE / 2) {
        draw_case_spine(&clipped, fill, top, height);
    } else {
        canvas_fill_rect(&clipped, (Rect){0, top, SCREEN_WIDTH, height}, fill);
    }
    if (open < TEXT_GONE) {
        draw_closed(&clipped, spine, top, fade_of(TEXT_GONE - open, TEXT_GONE));
    }
    if (open > 0) {
        if (index != shelf->list.selected) {
            look.cover = (CoverArt){.present = false, .placeholder = spine->color};
        }
        draw_open(&clipped, spine, top, look, open);
    }
}

static void draw_letters(Canvas *canvas, const Shelf *shelf, const Palette *palette)
{
    canvas_fill_rect(canvas, (Rect){0, LETTERS_TOP, SCREEN_WIDTH, BAND_HEIGHT}, palette->sel_bg);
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
        draw_text(canvas, style, (Point){x, LETTERS_TOP + 42}, text);
    }
    draw_pointer_down(canvas, (Point){120, LETTERS_TOP + 12}, 6, palette->acc);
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
    draw_pointer_right(canvas, (Point){7, POINTER_MID}, 7, palette->acc);
    if (look.now_ms < shelf->letters_until_ms) {
        draw_letters(canvas, shelf, palette);
    }
}
