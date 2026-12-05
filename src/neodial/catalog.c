#include "neodial/catalog.h"

#include "core/string_builder.h"

void catalog_string(const Library *library, uint32_t offset, char *buffer, size_t capacity)
{
    if (!library_read_string(library, offset, buffer, capacity)) {
        buffer[0] = '\0';
    }
}

static void group_name(const Library *library, LibrarySection section, uint16_t index, char *buffer,
                       size_t capacity)
{
    LibraryGroup group;
    buffer[0] = '\0';
    if (library_read_group(library, section, index, &group)) {
        catalog_string(library, group.name, buffer, capacity);
    }
}

void catalog_artist(const Library *library, uint16_t artist, char *buffer, size_t capacity)
{
    group_name(library, LIBRARY_ARTISTS, artist, buffer, capacity);
}

void catalog_join(char *buffer, size_t capacity, const char *left, const char *right)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, left);
    if (left[0] != '\0' && right[0] != '\0') {
        string_builder_append(&builder, " \xC2\xB7 ");
    }
    string_builder_append(&builder, right);
}

bool catalog_album(const Library *library, uint16_t album, CatalogAlbum *result)
{
    LibraryAlbum record;
    if (!library_read_album(library, album, &record)) {
        return false;
    }
    *result =
        (CatalogAlbum){.index = album, .year = record.year, .track_count = record.track_count};
    catalog_string(library, record.title, result->title, sizeof result->title);
    group_name(library, LIBRARY_ALBUM_ARTISTS, record.album_artist, result->artist,
               sizeof result->artist);
    return true;
}

bool catalog_track(const Library *library, uint16_t track, CatalogTrack *result)
{
    LibraryTrack record;
    LibraryAlbum album;
    if (!library_read_track(library, track, &record)) {
        return false;
    }
    *result =
        (CatalogTrack){.index = track, .album = record.album, .duration_ms = record.duration_ms};
    catalog_string(library, record.title, result->title, sizeof result->title);
    catalog_artist(library, record.artist, result->artist, sizeof result->artist);
    if (library_read_album(library, record.album, &album)) {
        catalog_string(library, album.title, result->album_title, sizeof result->album_title);
    }
    return true;
}

uint32_t catalog_count(const Library *library, BrowseQuery query)
{
    return browse_count(library, query);
}

bool catalog_index_at(const Library *library, BrowseQuery query, uint32_t position, uint16_t *index)
{
    BrowseItem item;
    if (!browse_item(library, query, position, &item)) {
        return false;
    }
    *index = item.index;
    return true;
}
