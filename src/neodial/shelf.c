#include "neodial/shelf.h"

#include "core/string_builder.h"
#include "gfx/image.h"
#include "neodial/chrome.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/motion.h"

enum {
    SCREEN_WIDTH = 240,
    COVER = 112,
    HINGE = 9,
    CENTRE_LEFT = 68,
    RIGHT_FIRST = 186,
    LEFT_FIRST = 42,
    SLIVER = 8,
    SPINE_WIDTH = 15,
    RACK_PITCH = 23,
    NEAR_INNER = 108,
    NEAR_OUTER = 94,
    SHRINK = 6,
    MID_Y = 96,
    POINTER_TIP = 36,
    REFLECTION = 14,
    TITLE_Y = 188,
    DETAIL_Y = 206,
    SCALE_LEFT = 24,
    SCALE_WIDTH = 192,
    SCALE_Y = 236,
    LABEL_Y = 252,
    COUNT_Y = 282,
    TAB_SIZE = 30,
    TAB_LEFT = 8,
    RIDGE_FIRST = 3,
    RIDGE_SECOND = 6,
    DARK_BACKGROUND = 128,
    TRIG_ONE = 32767,
    LID_TURN = 13500,
    DATA_RADIUS = 38,
    SPINE_FLOOR = 72,
    LID_DEPTH = 480,
    DISC_RADIUS = 52,
    HUB_RADIUS = 17,
    HOLE_RADIUS = 7,
    FAR = (SHELF_REACH + 1) * MOTION_ONE
};

static const Color WHITE = COLOR_RGB(0xFF, 0xFF, 0xFF);
static const Color BLACK = COLOR_RGB(0x00, 0x00, 0x00);

typedef struct RackSlot {
    Quad face;
    Rect spine;
    uint16_t light_inner;
    uint16_t light_outer;
    bool left_side;
} RackSlot;

char shelf_letter_of(const char *title)
{
    char first = title[0];
    if (first >= 'a' && first <= 'z') {
        first = (char)(first - 32);
    }
    return first >= 'A' && first <= 'Z' ? first : '#';
}

void shelf_open(Shelf *shelf, const Library *library, const AlbumColors *colors, int selected)
{
    shelf->query = browse_root_query(BROWSE_ALBUMS);
    pointer_list_init(&shelf->list, (int)catalog_count(library, shelf->query), selected);
    shelf->window_first = -SHELF_WINDOW;
    shelf->letters_until_ms = 0;
    shelf->opening = false;
    shelf_prepare(shelf, library, colors);
}

void shelf_turn(Shelf *shelf, int direction, bool fast, uint32_t now_ms)
{
    if (shelf->opening) {
        return;
    }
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
    return shelf_album_at(shelf, shelf->list.selected, album);
}

bool shelf_album_at(const Shelf *shelf, int index, uint16_t *album)
{
    const ShelfSpine *spine = spine_at(shelf, index);
    if (spine == NULL) {
        return false;
    }
    *album = spine->album.index;
    return true;
}

int shelf_shown(const Shelf *shelf)
{
    int32_t position = shelf->list.position;
    return (int)((position + (position >= 0 ? MOTION_ONE / 2 : -MOTION_ONE / 2)) / MOTION_ONE);
}

bool shelf_settled(const Shelf *shelf)
{
    return shelf->list.position == shelf->list.selected * MOTION_ONE;
}

void shelf_begin_open(Shelf *shelf, uint32_t now_ms)
{
    shelf->list.position = shelf->list.selected * MOTION_ONE;
    shelf->letters_until_ms = 0;
    shelf->opening = true;
    shelf->opening_since_ms = now_ms;
}

bool shelf_opened(const Shelf *shelf, uint32_t now_ms)
{
    return shelf->opening && now_ms - shelf->opening_since_ms >= SHELF_OPEN_MS + SHELF_OPEN_HOLD_MS;
}

void shelf_end_open(Shelf *shelf)
{
    shelf->opening = false;
}

bool shelf_animating(const Shelf *shelf, uint32_t now_ms)
{
    return shelf->opening || !shelf_settled(shelf) || now_ms < shelf->letters_until_ms + 50;
}

static int lerp(int from, int to, int32_t amount)
{
    return from + (int)((to - from) * amount / MOTION_ONE);
}

static RackSlot rack_slot(int32_t distance)
{
    bool left = distance < 0;
    int32_t away = left ? -distance : distance;
    int face_left;
    int width = SLIVER;
    int inner = NEAR_INNER;
    int outer = NEAR_OUTER;
    int spine_width = SPINE_WIDTH;
    uint16_t light_inner = (uint16_t)(COLOR_LIGHT_FULL * 3 / 4);
    uint16_t light_outer = (uint16_t)(COLOR_LIGHT_FULL / 2);
    if (away <= MOTION_ONE) {
        face_left = lerp(CENTRE_LEFT, left ? LEFT_FIRST : RIGHT_FIRST, away);
        width = lerp(COVER, SLIVER, away);
        int32_t turned = away * (2 * MOTION_ONE - away) / MOTION_ONE;
        inner = lerp(COVER, NEAR_INNER, turned);
        outer = lerp(COVER, NEAR_OUTER, turned);
        spine_width = lerp(0, SPINE_WIDTH, away);
        light_inner = (uint16_t)lerp(COLOR_LIGHT_FULL, light_inner, away);
        light_outer = (uint16_t)lerp(COLOR_LIGHT_FULL * 3 / 4, light_outer, away);
    } else {
        int32_t beyond = away - MOTION_ONE;
        int shift = (int)(beyond * RACK_PITCH / MOTION_ONE);
        face_left = left ? LEFT_FIRST - shift : RIGHT_FIRST + shift;
        inner -= (int)(beyond * SHRINK / MOTION_ONE);
        outer = inner - (NEAR_INNER - NEAR_OUTER);
        light_inner = (uint16_t)(light_inner - beyond * (COLOR_LIGHT_FULL / 8) / MOTION_ONE);
        light_outer = (uint16_t)(light_outer - beyond * (COLOR_LIGHT_FULL / 8) / MOTION_ONE);
    }
    RackSlot slot = {.left_side = left, .light_inner = light_inner, .light_outer = light_outer};
    int near_height = left ? outer : inner;
    int far_height = left ? inner : outer;
    slot.face = (Quad){.left = face_left,
                       .width = width,
                       .left_top = MID_Y - near_height / 2,
                       .left_height = near_height,
                       .right_top = MID_Y - far_height / 2,
                       .right_height = far_height};
    int spine_left = left ? face_left - spine_width : face_left + width;
    slot.spine = (Rect){spine_left, MID_Y - outer / 2, spine_width, outer};
    return slot;
}

static void draw_spine(Canvas *canvas, Rect spine, Color body, bool left_side)
{
    if (spine.width <= 0) {
        return;
    }
    canvas_fill_rect(canvas, spine, body);
    int inner = left_side ? spine.x + spine.width - 1 : spine.x;
    int outer = left_side ? spine.x : spine.x + spine.width - 1;
    canvas_fill_rect(canvas, (Rect){inner, spine.y, 1, spine.height}, draw_fade(body, WHITE, 90));
    canvas_fill_rect(canvas, (Rect){outer, spine.y, 1, spine.height}, draw_fade(body, BLACK, 120));
    if (spine.width >= RIDGE_SECOND + 2) {
        Color ridge = draw_fade(body, WHITE, 45);
        int first = left_side ? outer + RIDGE_FIRST : outer - RIDGE_FIRST;
        int second = left_side ? outer + RIDGE_SECOND : outer - RIDGE_SECOND;
        canvas_fill_rect(canvas, (Rect){first, spine.y + 3, 1, spine.height - 6}, ridge);
        canvas_fill_rect(canvas, (Rect){second, spine.y + 3, 1, spine.height - 6}, ridge);
    }
}

static void draw_hinge(Canvas *canvas, Quad face, Color background)
{
    int width = HINGE * face.width / COVER;
    if (width < 2) {
        return;
    }
    Color plastic = draw_fade(background, BLACK, 150);
    Quad hinge = {.left = face.left - width,
                  .width = width,
                  .left_top = face.left_top - 1,
                  .left_height = face.left_height + 2,
                  .right_top = face.left_top - 1,
                  .right_height = face.left_height + 2};
    image_fill_quad(canvas, hinge, plastic);
    if (width >= RIDGE_SECOND + 2) {
        Color ridge = draw_fade(plastic, WHITE, 60);
        int top = face.left_top + 2;
        int height = face.left_height - 4;
        canvas_fill_rect(canvas, (Rect){hinge.left + RIDGE_FIRST, top, 1, height}, ridge);
        canvas_fill_rect(canvas, (Rect){hinge.left + RIDGE_SECOND, top, 1, height}, ridge);
    }
}

static void draw_case(Canvas *canvas, const ShelfSpine *spine, CoverArt art, int32_t distance,
                      const Palette *palette)
{
    RackSlot slot = rack_slot(distance);
    int32_t away = distance < 0 ? -distance : distance;
    uint16_t dim = (uint16_t)(COLOR_LIGHT_FULL - slot.light_outer);
    Color body = spine->color;
    int luminance = (int)color_luminance(body);
    if (luminance < SPINE_FLOOR) {
        body = draw_fade(body, WHITE, (uint8_t)((SPINE_FLOOR - luminance) * 2));
    }
    body = draw_fade(body, BLACK, (uint8_t)(dim * 255 / COLOR_LIGHT_FULL / 4));
    draw_spine(canvas, slot.spine, body, slot.left_side);
    if (away < MOTION_ONE) {
        draw_hinge(canvas, slot.face, palette->bg);
    }
    QuadLight light = slot.left_side ? (QuadLight){slot.light_outer, slot.light_inner}
                                     : (QuadLight){slot.light_inner, slot.light_outer};
    if (art.present) {
        image_draw_quad_lit(canvas, art.image, slot.face, light);
        if (color_luminance(palette->bg) < DARK_BACKGROUND) {
            QuadLight shine = {COLOR_LIGHT_FULL / 4, COLOR_LIGHT_FULL / 5};
            image_draw_reflection(canvas, art.image, slot.face, shine, REFLECTION);
        }
    } else {
        image_fill_quad(
            canvas, slot.face,
            draw_fade(art.placeholder, BLACK, (uint8_t)(dim * 255 / COLOR_LIGHT_FULL / 2)));
    }
}

static int32_t open_amount(const Shelf *shelf, uint32_t now_ms)
{
    uint32_t elapsed = now_ms - shelf->opening_since_ms;
    int32_t amount =
        elapsed >= SHELF_OPEN_MS ? MOTION_ONE : (int32_t)(elapsed * MOTION_ONE / SHELF_OPEN_MS);
    return amount * (2 * MOTION_ONE - amount) / MOTION_ONE;
}

static void draw_tray(Canvas *canvas, Rect tray, Color album)
{
    Color plastic = COLOR_RGB(0x16, 0x16, 0x18);
    canvas_fill_rect(canvas, tray, plastic);
    Point centre = {tray.x + tray.width / 2, tray.y + tray.height / 2};
    Color silver = COLOR_RGB(0xD9, 0xDB, 0xDE);
    draw_disc(canvas, centre, 2 * DISC_RADIUS, silver);
    draw_disc(canvas, centre, 2 * DATA_RADIUS + 2, draw_fade(silver, album, 90));
    draw_disc(canvas, centre, 2 * DATA_RADIUS, silver);
    draw_disc(canvas, centre, 2 * HUB_RADIUS, COLOR_RGB(0xB4, 0xB8, 0xBE));
    draw_disc(canvas, centre, 2 * HUB_RADIUS - 4, COLOR_RGB(0x8E, 0x93, 0x9A));
    draw_disc(canvas, centre, 2 * HOLE_RADIUS, plastic);
}

static void draw_lid(Canvas *canvas, CoverArt art, Color album, int32_t amount)
{
    int angle = (int)(amount * LID_TURN / MOTION_ONE);
    int cosine = draw_cos(angle);
    int depth = COVER * draw_sin(angle) / TRIG_ONE;
    int near = COVER * LID_DEPTH / (LID_DEPTH - depth);
    int reach = COVER * cosine / TRIG_ONE * LID_DEPTH / (LID_DEPTH - depth);
    if (reach == 0) {
        return;
    }
    int hinge_top = MID_Y - COVER / 2;
    int free_top = MID_Y - near / 2;
    if (reach > 0) {
        Quad lid = {.left = CENTRE_LEFT,
                    .width = reach,
                    .left_top = hinge_top,
                    .left_height = COVER,
                    .right_top = free_top,
                    .right_height = near};
        uint16_t light =
            (uint16_t)(COLOR_LIGHT_FULL / 2 + COLOR_LIGHT_FULL / 2 * cosine / TRIG_ONE);
        if (art.present) {
            image_draw_quad_lit(canvas, art.image, lid, (QuadLight){light, light});
        } else {
            image_fill_quad(canvas, lid, art.placeholder);
        }
        return;
    }
    Quad inside = {.left = CENTRE_LEFT + reach,
                   .width = -reach,
                   .left_top = free_top,
                   .left_height = near,
                   .right_top = hinge_top,
                   .right_height = COVER};
    image_fill_quad(canvas, inside, draw_fade(COLOR_RGB(0xF2, 0xF0, 0xEA), album, 40));
}

static void draw_open_case(Canvas *canvas, const Shelf *shelf, const ShelfSpine *spine,
                           CoverArt art, const ShelfLook *look)
{
    Rect tray = {CENTRE_LEFT, MID_Y - COVER / 2, COVER, COVER};
    draw_hinge(canvas,
               (Quad){.left = CENTRE_LEFT,
                      .width = COVER,
                      .left_top = tray.y,
                      .left_height = COVER,
                      .right_top = tray.y,
                      .right_height = COVER},
               look->palette->bg);
    draw_tray(canvas, tray, spine->color);
    draw_lid(canvas, art, spine->color, open_amount(shelf, look->now_ms));
}

static CoverArt art_for(const Shelf *shelf, const ShelfLook *look, int index,
                        const ShelfSpine *spine)
{
    if (index == shelf->list.selected && look->cover.present) {
        return look->cover;
    }
    int slot = index - look->halves_first;
    if (slot >= 0 && slot < SHELF_COVERS && look->halves[slot].present) {
        return look->halves[slot];
    }
    return (CoverArt){.present = false, .placeholder = spine->color};
}

static void draw_rack(Canvas *canvas, const Shelf *shelf, const ShelfLook *look)
{
    int shown = shelf_shown(shelf);
    for (int step = SHELF_REACH + 1; step >= 0; step--) {
        for (int side = 1; side >= -1; side -= 2) {
            if (step == 0 && side < 0) {
                continue;
            }
            int index = shown + side * step;
            const ShelfSpine *spine = spine_at(shelf, index);
            int32_t distance = pointer_list_offset(&shelf->list, index);
            if (spine == NULL || distance >= FAR || distance <= -FAR) {
                continue;
            }
            CoverArt art = art_for(shelf, look, index, spine);
            if (shelf->opening && index == shelf->list.selected) {
                draw_open_case(canvas, shelf, spine, art, look);
                continue;
            }
            draw_case(canvas, spine, art, distance, look->palette);
        }
    }
}

static int scale_x(char letter)
{
    int place = letter == '#' ? 0 : letter - 'A' + 1;
    return SCALE_LEFT + place * SCALE_WIDTH / 26;
}

static void draw_scale(Canvas *canvas, const Palette *palette, char letter)
{
    canvas_fill_rect(canvas, (Rect){SCALE_LEFT, SCALE_Y, SCALE_WIDTH + 1, 1}, palette->mute);
    static const char LABELS[] = "#AFKPUZ";
    DrawText style = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute, .align = DRAW_CENTER};
    for (int index = 0; LABELS[index] != '\0'; index++) {
        int x = scale_x(LABELS[index]);
        canvas_fill_rect(canvas, (Rect){x, SCALE_Y - 4, 1, 4}, palette->mute);
        char text[2] = {LABELS[index], '\0'};
        draw_text(canvas, style, (Point){x, LABEL_Y}, text);
    }
    canvas_fill_rect(canvas, (Rect){scale_x(letter) - 1, SCALE_Y - 8, 2, 10}, palette->acc);
}

static void draw_names(Canvas *canvas, const Shelf *shelf, const ShelfSpine *spine,
                       const Palette *palette)
{
    DrawText title = {.font = &FONT_NEODIAL_MEDIUM_15,
                      .color = palette->ink,
                      .align = DRAW_CENTER,
                      .max_width = 220};
    draw_text(canvas, title, (Point){SCREEN_WIDTH / 2, TITLE_Y}, spine->album.title);
    char year[8] = "";
    if (spine->album.year != 0) {
        StringBuilder builder = string_builder_make(year, sizeof year);
        string_builder_append_unsigned(&builder, spine->album.year);
    }
    char detail[CATALOG_TEXT_BYTES];
    catalog_join(detail, sizeof detail, spine->album.artist, year);
    DrawText line = {.font = &FONT_NEODIAL_REGULAR_12,
                     .color = palette->mute,
                     .align = DRAW_CENTER,
                     .max_width = 220};
    draw_text(canvas, line, (Point){SCREEN_WIDTH / 2, DETAIL_Y}, detail);
    draw_scale(canvas, palette, shelf_letter_of(spine->album.title));
    char count[24];
    StringBuilder builder = string_builder_make(count, sizeof count);
    string_builder_append_unsigned(&builder, (uint32_t)shelf->list.selected + 1);
    string_builder_append(&builder, " OF ");
    string_builder_append_unsigned(&builder, (uint32_t)shelf->list.count);
    DrawText small = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, small, (Point){SCREEN_WIDTH / 2, COUNT_Y}, count);
}

static void draw_letter_tab(Canvas *canvas, const ShelfSpine *spine, const Palette *palette)
{
    Rect tab = {TAB_LEFT, MID_Y - TAB_SIZE / 2, TAB_SIZE, TAB_SIZE};
    draw_pill(canvas, tab, palette->acc);
    char text[2] = {shelf_letter_of(spine->album.title), '\0'};
    DrawText style = {.font = &FONT_NEODIAL_MEDIUM_15, .color = palette->bg, .align = DRAW_CENTER};
    draw_text(canvas, style, (Point){TAB_LEFT + TAB_SIZE / 2, MID_Y + 6}, text);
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
    draw_rack(canvas, shelf, &look);
    if (!shelf->opening) {
        draw_pointer_down(canvas, (Point){CENTRE_LEFT + COVER / 2, POINTER_TIP}, 6, palette->acc);
    }
    const ShelfSpine *selected = spine_at(shelf, shelf->list.selected);
    if (selected == NULL) {
        return;
    }
    draw_names(canvas, shelf, selected, palette);
    if (look.now_ms < shelf->letters_until_ms) {
        draw_letter_tab(canvas, selected, palette);
    }
}
