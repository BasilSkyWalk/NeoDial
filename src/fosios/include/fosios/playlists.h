#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/album_colors.h"
#include "fosios/catalog.h"
#include "fosios/palette.h"
#include "fosios/pointer_list.h"
#include "gfx/canvas.h"

enum {
    PLAYLISTS_WINDOW = 8,
    PLAYLISTS_ABOVE = 3
};

typedef struct PlaylistRow {
    bool valid;
    uint16_t index;
    uint32_t songs;
    uint32_t minutes;
    Color color;
    char name[CATALOG_TEXT_BYTES];
} PlaylistRow;

typedef struct Playlists {
    PointerList list;
    int window_first;
    PlaylistRow rows[PLAYLISTS_WINDOW];
} Playlists;

uint32_t playlists_count(const Library *library);
bool playlists_read_row(const Library *library, const AlbumColors *colors, uint32_t position,
                        PlaylistRow *row);
void playlists_open(Playlists *screen, const Library *library, const AlbumColors *colors,
                    int selected);
void playlists_prepare(Playlists *screen, const Library *library, const AlbumColors *colors);
bool playlists_selected(const Playlists *screen, uint16_t *playlist);
void playlists_draw(Canvas *canvas, const Playlists *screen, const Palette *palette,
                    int battery_percent);
