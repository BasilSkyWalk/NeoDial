#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/canvas.h"
#include "neodial/catalog.h"
#include "neodial/cover.h"
#include "neodial/palette.h"
#include "neodial/pointer_list.h"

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
    uint16_t cover_album;
    char title[CATALOG_TEXT_BYTES];
    char detail[CATALOG_TEXT_BYTES];
    char summary[48];
    int tracks;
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
void tracklist_open_album(TrackList *list, const Library *library, uint16_t album);
void tracklist_prepare(TrackList *list, const Library *library);
bool tracklist_on_back(const TrackList *list);
uint32_t tracklist_track_position(const TrackList *list);
void tracklist_draw(Canvas *canvas, const TrackList *list, TrackListLook look);
