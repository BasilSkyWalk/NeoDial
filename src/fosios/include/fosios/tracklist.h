#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "fosios/catalog.h"
#include "fosios/cover.h"
#include "fosios/palette.h"
#include "fosios/pointer_list.h"
#include "gfx/canvas.h"

enum {
    TRACKLIST_WINDOW = 10,
    TRACKLIST_ABOVE = 4,
    TRACKLIST_MOST_SUMMED = 500
};

typedef struct TrackRow {
    bool valid;
    CatalogTrack track;
} TrackRow;

typedef struct TrackList {
    BrowseQuery query;
    bool playlist;
    uint16_t cover_album;
    char title[CATALOG_TEXT_BYTES];
    char detail[CATALOG_TEXT_BYTES];
    char summary[48];
    PointerList list;
    int window_first;
    TrackRow rows[TRACKLIST_WINDOW];
} TrackList;

typedef struct TrackListLook {
    const Palette *palette;
    CoverArt cover;
    int battery_percent;
    int playing_track;
} TrackListLook;

BrowseQuery tracklist_album_query(uint16_t album);
BrowseQuery tracklist_playlist_query(uint16_t playlist);
void tracklist_open_album(TrackList *list, const Library *library, uint16_t album);
void tracklist_open_playlist(TrackList *list, const Library *library, uint16_t playlist);
void tracklist_prepare(TrackList *list, const Library *library);
void tracklist_draw(Canvas *canvas, const TrackList *list, TrackListLook look);
uint32_t tracklist_minutes(const Library *library, BrowseQuery query, uint32_t count);
