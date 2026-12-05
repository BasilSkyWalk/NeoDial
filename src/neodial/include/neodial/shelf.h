#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/album_colors.h"
#include "gfx/canvas.h"
#include "neodial/catalog.h"
#include "neodial/cover.h"
#include "neodial/palette.h"
#include "neodial/pointer_list.h"

enum {
    SHELF_WINDOW = 16,
    SHELF_WINDOW_ABOVE = 6,
    SHELF_LETTERS_MS = 700
};

typedef struct ShelfSpine {
    bool valid;
    CatalogAlbum album;
    Color color;
} ShelfSpine;

typedef struct Shelf {
    BrowseQuery query;
    PointerList list;
    int window_first;
    ShelfSpine spines[SHELF_WINDOW];
    uint32_t letters_until_ms;
} Shelf;

typedef struct ShelfLook {
    const Palette *palette;
    CoverArt cover;
    int battery_percent;
    uint32_t now_ms;
} ShelfLook;

void shelf_open(Shelf *shelf, const Library *library, const AlbumColors *colors, int selected);
void shelf_turn(Shelf *shelf, int direction, bool fast, uint32_t now_ms);
void shelf_update(Shelf *shelf, uint32_t fraction);
void shelf_prepare(Shelf *shelf, const Library *library, const AlbumColors *colors);
bool shelf_selected_album(const Shelf *shelf, uint16_t *album);
char shelf_letter_of(const char *title);
bool shelf_animating(const Shelf *shelf, uint32_t now_ms);
void shelf_draw(Canvas *canvas, const Shelf *shelf, ShelfLook look);
