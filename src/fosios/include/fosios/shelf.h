#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/album_colors.h"
#include "fosios/catalog.h"
#include "fosios/cover.h"
#include "fosios/palette.h"
#include "fosios/pointer_list.h"
#include "gfx/canvas.h"

enum {
    SHELF_WINDOW = 16,
    SHELF_WINDOW_ABOVE = 6,
    SHELF_LETTERS_MS = 700,
    SHELF_LETTER_COUNT = 26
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
    int32_t letter_position;
    uint32_t letters_present;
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
int shelf_letter_of(const char *title);
bool shelf_animating(const Shelf *shelf, uint32_t now_ms);
void shelf_draw(Canvas *canvas, const Shelf *shelf, ShelfLook look);
