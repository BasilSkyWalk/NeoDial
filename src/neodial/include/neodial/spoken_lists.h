#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/player.h"
#include "engine/spoken_store.h"
#include "library/library_browse.h"
#include "neodial/row_list.h"

typedef struct SpokenList {
    SpokenKind kind;
    bool root;
    BrowseQuery query;
    uint32_t count;
    char title[ROW_TEXT_BYTES];
} SpokenList;

typedef struct SpokenSummary {
    bool present;
    uint32_t count;
    uint32_t in_progress;
    char title[ROW_TEXT_BYTES];
    char detail[ROW_TEXT_BYTES];
} SpokenSummary;

bool spoken_list_shelf(SpokenList *list, const Library *library, SpokenKind kind);
bool spoken_list_open(SpokenList *child, const Library *library, const SpokenList *parent,
                      int index);
bool spoken_list_item(const SpokenList *list, const Library *library, int index, BrowseItem *item);
bool spoken_list_row(const SpokenList *list, const Library *library, const SpokenStore *store,
                     int index, ListRow *row);
bool spoken_list_play(const SpokenList *list, const Library *library, const SpokenStore *store,
                      Player *player, int index);
SpokenSummary spoken_list_summary(const Library *library, const SpokenStore *store,
                                  SpokenKind kind);
void spoken_upper(char *text);
