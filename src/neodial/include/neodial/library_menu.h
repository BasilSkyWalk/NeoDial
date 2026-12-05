#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "library/library_browse.h"
#include "neodial/row_list.h"

enum {
    LIBRARY_MENU_DEPTH = 8,
    LIBRARY_MENU_BACK_ROW = 0,
    LIBRARY_MENU_NO_TRACK = -1
};

typedef enum LibraryEntry {
    LIBRARY_ENTRY_SONGS,
    LIBRARY_ENTRY_ARTISTS,
    LIBRARY_ENTRY_ALBUM_ARTISTS,
    LIBRARY_ENTRY_ALBUMS,
    LIBRARY_ENTRY_GENRES,
    LIBRARY_ENTRY_PLAYLISTS,
    LIBRARY_ENTRY_FOLDERS,
    LIBRARY_ENTRY_COUNT
} LibraryEntry;

typedef struct LibraryLevel {
    bool menu;
    bool plays;
    BrowseQuery query;
    int count;
    int selected;
    char title[ROW_TEXT_BYTES];
} LibraryLevel;

typedef struct LibraryMenu {
    LibraryLevel levels[LIBRARY_MENU_DEPTH];
    int depth;
} LibraryMenu;

typedef enum LibraryChoice {
    LIBRARY_CHOICE_NONE,
    LIBRARY_CHOICE_EMPTY,
    LIBRARY_CHOICE_OPENED,
    LIBRARY_CHOICE_BACK,
    LIBRARY_CHOICE_PLAY
} LibraryChoice;

typedef struct LibraryPick {
    LibraryChoice choice;
    BrowseQuery source;
    uint32_t position;
    uint16_t track;
} LibraryPick;

typedef struct LibraryTotals {
    uint32_t songs;
    uint32_t artists;
    uint32_t albums;
    uint32_t playlists;
} LibraryTotals;

void library_menu_open(LibraryMenu *menu);
LibraryLevel *library_menu_top(LibraryMenu *menu);
LibraryTotals library_menu_totals(const Library *library);
bool library_menu_row(const LibraryLevel *level, const Library *library, int index,
                      int playing_track, ListRow *row);
LibraryPick library_menu_choose(LibraryMenu *menu, const Library *library, int index);
bool library_menu_plays(const LibraryLevel *level);
void library_menu_label(const LibraryLevel *level, char *buffer, size_t capacity);
void library_menu_context(const LibraryLevel *level, char *buffer, size_t capacity);
bool library_menu_lettered(const LibraryLevel *level);
int library_menu_jump(const LibraryLevel *level, const Library *library, int selected,
                      int direction);
char library_menu_letter(const LibraryLevel *level, const Library *library, int index);
