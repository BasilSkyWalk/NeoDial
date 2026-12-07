#include "neodial/shelf.h"

#include "core/string_builder.h"
#include "gfx/image.h"
#include "neodial/chrome.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/motion.h"

enum {
    SCREEN_WIDTH = 240,
    CASE = 160,
    HINGE = 12,
    CENTRE_LEFT = 46,
    RIGHT_FIRST = 212,
    LEFT_FIRST = 28,
    SLIVER = 0,
    SPINE_WIDTH = 16,
    RACK_PITCH = 24,
    NEAR_INNER = 144,
    NEAR_OUTER = 138,
    TRAY_END = 3,
    SHRINK = 8,
    MID_Y = 120,
    REFLECTION = 14,
    TITLE_Y = 242,
    DETAIL_Y = 261,
    COUNT_Y = 298,
    TAB_SIZE = 30,
    TAB_INSET = 8,
    DARK_BACKGROUND = 128,
    TRIG_ONE = 32767,
    LID_TURN = 11500,
    OPEN_SHIFT = 34,
    PAGE_LINES = 5,
    PAGE_ROWS = 16,
    LID_DEPTH = 1100,
    DISC_RADIUS = 74,
    DATA_RADIUS = 55,
    HUB_RADIUS = 23,
    HOLE_RADIUS = 9,
    SPINE_FLOOR = 72,
    INSET = 5,
    KNUCKLE = 16,
    PLASTIC_LIFT = 150,
    EDGE_SHADE = 90,
    REST_SHADE = 31,
    GLARE_ALPHA = 80,
    FAR = (SHELF_REACH + 1) * MOTION_ONE
};

static const Color WHITE = COLOR_RGB(0xFF, 0xFF, 0xFF);
static const Color BLACK = COLOR_RGB(0x00, 0x00, 0x00);
static const Color TRAY = COLOR_RGB(0x16, 0x16, 0x18);
static const Color HINGE_EDGE = COLOR_RGB(0x7A, 0x7A, 0x7C);
static const Color HINGE_SOFT = COLOR_RGB(0x3F, 0x3F, 0x41);
static const Color HINGE_LID = COLOR_RGB(0x56, 0x56, 0x57);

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
        width = lerp(CASE, SLIVER, away);
        int32_t turned = away * (2 * MOTION_ONE - away) / MOTION_ONE;
        inner = lerp(CASE, NEAR_INNER, turned);
        outer = lerp(CASE, NEAR_OUTER, turned);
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
    canvas_fill_rect(canvas, (Rect){spine.x, spine.y, spine.width, TRAY_END}, TRAY);
    canvas_fill_rect(
        canvas, (Rect){spine.x, spine.y + spine.height - TRAY_END, spine.width, TRAY_END}, TRAY);
}

static void draw_hinge(Canvas *canvas, Quad face)
{
    int width = HINGE * face.width / CASE;
    if (width < 2) {
        return;
    }
    int left = face.left - width;
    int top = face.left_top;
    int height = face.left_height;
    canvas_fill_rect(canvas, (Rect){left, top, width, height}, TRAY);
    canvas_fill_rect(canvas, (Rect){left, top, 1, height}, HINGE_EDGE);
    canvas_fill_rect(canvas, (Rect){left + width / 3, top, 2, height}, HINGE_SOFT);
    canvas_fill_rect(canvas, (Rect){face.left - 1, top, 1, height}, HINGE_LID);
    int knuckle = KNUCKLE * height / CASE;
    int lower = top + height - knuckle;
    canvas_fill_rect(canvas, (Rect){left, top, width, knuckle}, HINGE_SOFT);
    canvas_fill_rect(canvas, (Rect){left, lower, width, knuckle}, HINGE_SOFT);
    canvas_fill_rect(canvas, (Rect){left, top, width, 1}, HINGE_EDGE);
    canvas_fill_rect(canvas, (Rect){left, lower, width, 1}, HINGE_EDGE);
}

static Quad inset_quad(Quad face, int by)
{
    return (Quad){.left = face.left + by,
                  .width = face.width - 2 * by,
                  .left_top = face.left_top + by,
                  .left_height = face.left_height - 2 * by,
                  .right_top = face.right_top + by,
                  .right_height = face.right_height - 2 * by};
}

static uint8_t glare_of(int32_t away)
{
    return away < MOTION_ONE ? (uint8_t)(GLARE_ALPHA * (MOTION_ONE - away) / MOTION_ONE) : 0;
}

static Quad draw_shell(Canvas *canvas, Quad face, const Palette *palette, uint8_t shade)
{
    Color plastic = draw_fade(draw_fade(palette->bg, WHITE, PLASTIC_LIFT), BLACK, shade);
    image_fill_quad(canvas, face, draw_fade(palette->bg, BLACK, EDGE_SHADE));
    image_fill_quad(canvas, inset_quad(face, 1), plastic);
    return inset_quad(face, (INSET * face.width + CASE - 1) / CASE);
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
        draw_hinge(canvas, slot.face);
    }
    QuadLight light = slot.left_side ? (QuadLight){slot.light_outer, slot.light_inner}
                                     : (QuadLight){slot.light_inner, slot.light_outer};
    uint8_t shade = (uint8_t)(dim * 255 / COLOR_LIGHT_FULL / 2);
    Quad booklet = draw_shell(canvas, slot.face, palette, shade);
    if (away == 0) {
        light = (QuadLight){COLOR_LIGHT_FULL, COLOR_LIGHT_FULL};
    }
    if (!art.present) {
        image_fill_quad(canvas, booklet, draw_fade(art.placeholder, BLACK, shade));
    } else if (booklet.width > art.image.width) {
        cover_draw_quad_smooth(canvas, art.image, booklet, light, glare_of(away));
    } else {
        image_draw_quad_lit(canvas, art.image, booklet, light);
    }
    if (!art.present) {
        return;
    }
    if (color_luminance(palette->bg) < DARK_BACKGROUND) {
        QuadLight shine = {COLOR_LIGHT_FULL / 4, COLOR_LIGHT_FULL / 5};
        image_draw_reflection(canvas, art.image, slot.face, shine, REFLECTION);
    }
}

void shelf_draw_small_case(Canvas *canvas, CoverArt art, Rect face, const Palette *palette)
{
    Quad quad = {.left = face.x,
                 .width = face.width,
                 .left_top = face.y,
                 .left_height = face.height,
                 .right_top = face.y,
                 .right_height = face.height};
    draw_hinge(canvas, quad);
    Quad booklet = draw_shell(canvas, quad, palette, 0);
    if (!art.present) {
        image_fill_quad(canvas, booklet, art.placeholder);
        return;
    }
    QuadLight light = {COLOR_LIGHT_FULL, COLOR_LIGHT_FULL};
    cover_draw_quad_smooth(canvas, art.image, booklet, light, GLARE_ALPHA / 2);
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
    Color plastic = TRAY;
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

static void draw_page(Canvas *canvas, Quad page, Color paper)
{
    image_fill_quad(canvas, page, paper);
    for (int line = 0; line < PAGE_LINES; line++) {
        bool heading = line == 0;
        int32_t from = MOTION_ONE / 5;
        int32_t to = heading ? MOTION_ONE / 2 : MOTION_ONE * 4 / 5;
        int row = 3 + 2 * line;
        int thick = heading ? 3 : 1;
        Quad text = {
            .left = page.left + (int)(page.width * from / MOTION_ONE),
            .width = (int)(page.width * (to - from) / MOTION_ONE),
            .left_top = lerp(page.left_top, page.right_top, from) +
                        lerp(page.left_height, page.right_height, from) * row / PAGE_ROWS,
            .left_height = thick,
            .right_top = lerp(page.left_top, page.right_top, to) +
                         lerp(page.left_height, page.right_height, to) * row / PAGE_ROWS,
            .right_height = thick,
        };
        image_fill_quad(canvas, text, draw_fade(paper, BLACK, heading ? 150 : 70));
    }
}

static void draw_lid(Canvas *canvas, CoverArt art, Color album, int32_t amount,
                     const Palette *palette, int hinge_x)
{
    int angle = (int)(amount * LID_TURN / MOTION_ONE);
    int cosine = draw_cos(angle);
    int depth = CASE * draw_sin(angle) / TRIG_ONE;
    int near = CASE * LID_DEPTH / (LID_DEPTH - depth);
    int reach = CASE * cosine / TRIG_ONE * LID_DEPTH / (LID_DEPTH - depth);
    if (reach == 0) {
        return;
    }
    int hinge_top = MID_Y - CASE / 2;
    int free_top = MID_Y - near / 2;
    if (reach > 0) {
        Quad lid = {.left = hinge_x,
                    .width = reach,
                    .left_top = hinge_top,
                    .left_height = CASE,
                    .right_top = free_top,
                    .right_height = near};
        uint16_t light =
            (uint16_t)(COLOR_LIGHT_FULL / 2 + COLOR_LIGHT_FULL / 2 * cosine / TRIG_ONE);
        Quad booklet = draw_shell(canvas, lid, palette, REST_SHADE);
        if (art.present) {
            cover_draw_quad_smooth(canvas, art.image, booklet, (QuadLight){light, light},
                                   glare_of(amount));
        } else {
            image_fill_quad(canvas, booklet, art.placeholder);
        }
        return;
    }
    Quad inside = {.left = hinge_x + reach,
                   .width = -reach,
                   .left_top = free_top,
                   .left_height = near,
                   .right_top = hinge_top,
                   .right_height = CASE};
    draw_page(canvas, draw_shell(canvas, inside, palette, REST_SHADE),
              draw_fade(COLOR_RGB(0xF2, 0xF0, 0xEA), album, 64));
}

static void draw_open_case(Canvas *canvas, const Shelf *shelf, const ShelfSpine *spine,
                           CoverArt art, const ShelfLook *look)
{
    int32_t amount = open_amount(shelf, look->now_ms);
    Rect tray = {lerp(CENTRE_LEFT, CENTRE_LEFT + OPEN_SHIFT, amount), MID_Y - CASE / 2, CASE, CASE};
    draw_tray(canvas, tray, spine->color);
    draw_lid(canvas, art, spine->color, amount, look->palette, tray.x);
    draw_hinge(canvas, (Quad){.left = tray.x,
                              .width = CASE,
                              .left_top = tray.y,
                              .left_height = CASE,
                              .right_top = tray.y,
                              .right_height = CASE});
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
    Rect tab = {CENTRE_LEFT + TAB_INSET, MID_Y - CASE / 2 + TAB_INSET, TAB_SIZE, TAB_SIZE};
    draw_pill(canvas, tab, palette->acc);
    char text[2] = {shelf_letter_of(spine->album.title), '\0'};
    DrawText style = {.font = &FONT_NEODIAL_MEDIUM_15, .color = palette->bg, .align = DRAW_CENTER};
    draw_text(canvas, style, (Point){tab.x + TAB_SIZE / 2, tab.y + TAB_SIZE / 2 + 6}, text);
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
    const ShelfSpine *selected = spine_at(shelf, shelf->list.selected);
    if (selected == NULL) {
        return;
    }
    draw_names(canvas, shelf, selected, palette);
    if (look.now_ms < shelf->letters_until_ms) {
        draw_letter_tab(canvas, selected, palette);
    }
}
