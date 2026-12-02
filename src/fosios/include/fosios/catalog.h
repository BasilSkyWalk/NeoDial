#pragma once

#include <stddef.h>
#include <stdint.h>

#include "library/library.h"
#include "library/library_browse.h"

enum {
    CATALOG_TEXT_BYTES = 64
};

typedef struct CatalogAlbum {
    uint16_t index;
    uint16_t year;
    uint16_t track_count;
    char title[CATALOG_TEXT_BYTES];
    char artist[CATALOG_TEXT_BYTES];
} CatalogAlbum;

typedef struct CatalogTrack {
    uint16_t index;
    uint16_t album;
    uint32_t duration_ms;
    char title[CATALOG_TEXT_BYTES];
    char artist[CATALOG_TEXT_BYTES];
    char album_title[CATALOG_TEXT_BYTES];
} CatalogTrack;

void catalog_string(const Library *library, uint32_t offset, char *buffer, size_t capacity);
void catalog_artist(const Library *library, uint16_t artist, char *buffer, size_t capacity);
void catalog_join(char *buffer, size_t capacity, const char *left, const char *right);
bool catalog_album(const Library *library, uint16_t album, CatalogAlbum *result);
bool catalog_track(const Library *library, uint16_t track, CatalogTrack *result);
uint32_t catalog_count(const Library *library, BrowseQuery query);
bool catalog_index_at(const Library *library, BrowseQuery query, uint32_t position,
                      uint16_t *index);
