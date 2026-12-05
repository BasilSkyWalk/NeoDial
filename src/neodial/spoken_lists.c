#include "neodial/spoken_lists.h"

#include "core/string_builder.h"
#include "neodial/chrome.h"

void spoken_upper(char *text)
{
    for (; *text != '\0'; text++) {
        if (*text >= 'a' && *text <= 'z') {
            *text = (char)(*text - 32);
        }
    }
}

static void copy(char *buffer, uint32_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text);
}

bool spoken_list_shelf(SpokenList *list, const Library *library, SpokenKind kind)
{
    uint16_t folder = 0;
    *list = (SpokenList){.kind = kind, .root = true, .query = browse_root_query(BROWSE_FOLDER)};
    if (!spoken_shelf_folder(library, kind, &folder)) {
        return false;
    }
    BrowseItem item = {.kind = BROWSE_ITEM_FOLDER, .group = LIBRARY_FOLDERS, .index = folder};
    if (!browse_child(list->query, item, &list->query)) {
        return false;
    }
    list->count = browse_count(library, list->query);
    copy(list->title, sizeof list->title, kind == SPOKEN_PODCAST ? "Podcasts" : "Books");
    return list->count > 0;
}

bool spoken_list_item(const SpokenList *list, const Library *library, int index, BrowseItem *item)
{
    return index >= 0 && (uint32_t)index < list->count &&
           browse_item(library, list->query, (uint32_t)index, item);
}

static bool item_name(const SpokenList *list, const Library *library, BrowseItem item, char *buffer,
                      uint32_t capacity)
{
    char ignored[4];
    BrowseText text = {.label = buffer,
                       .label_capacity = capacity,
                       .detail = ignored,
                       .detail_capacity = sizeof ignored};
    return browse_item_text(library, list->query, item, text);
}

bool spoken_list_open(SpokenList *child, const Library *library, const SpokenList *parent,
                      int index)
{
    BrowseItem item;
    if (!spoken_list_item(parent, library, index, &item) || item.kind != BROWSE_ITEM_FOLDER) {
        return false;
    }
    *child = (SpokenList){.kind = parent->kind, .root = false};
    if (!browse_child(parent->query, item, &child->query)) {
        return false;
    }
    child->count = browse_count(library, child->query);
    (void)item_name(parent, library, item, child->title, sizeof child->title);
    return child->count > 0;
}

static void describe(const SpokenList *list, const Library *library, const SpokenStore *store,
                     BrowseItem item, ListRow *row)
{
    SpokenRow spoken = {
        .shelf = list->kind, .item = item, .detail = row->detail, .capacity = sizeof row->detail};
    if (spoken_store_describe(store, spoken)) {
        spoken_upper(row->detail);
        return;
    }
    LibraryTrack track;
    if (item.kind == BROWSE_ITEM_TRACK && library_read_track(library, item.index, &track)) {
        chrome_minutes_seconds(row->detail, track.duration_ms);
    }
}

static bool track_title(const Library *library, BrowseItem item, char *buffer, uint32_t capacity)
{
    LibraryTrack track;
    return item.kind == BROWSE_ITEM_TRACK && library_read_track(library, item.index, &track) &&
           library_read_string(library, track.title, buffer, capacity) && buffer[0] != '\0';
}

bool spoken_list_row(const SpokenList *list, const Library *library, const SpokenStore *store,
                     int index, ListRow *row)
{
    BrowseItem item;
    if (!spoken_list_item(list, library, index, &item)) {
        return false;
    }
    if (!track_title(library, item, row->title, sizeof row->title) &&
        !item_name(list, library, item, row->title, sizeof row->title)) {
        return false;
    }
    describe(list, library, store, item, row);
    return true;
}

static bool play_folder(const SpokenList *list, const Library *library, const SpokenStore *store,
                        Player *player, BrowseItem item)
{
    LibraryFolder folder;
    BrowseQuery child;
    if (!library_read_folder(library, item.index, &folder) ||
        !browse_child(list->query, item, &child)) {
        return false;
    }
    uint16_t chapter =
        list->kind == SPOKEN_AUDIOBOOK ? spoken_store_resume_chapter(store, item.index) : 0;
    PlayerListStart start = {
        .source = child, .position = (uint32_t)folder.subfolder_count + chapter, .in_order = true};
    return player_play_from(player, start);
}

bool spoken_list_play(const SpokenList *list, const Library *library, const SpokenStore *store,
                      Player *player, int index)
{
    BrowseItem item;
    if (!spoken_list_item(list, library, index, &item)) {
        return false;
    }
    if (item.kind == BROWSE_ITEM_FOLDER) {
        return play_folder(list, library, store, player, item);
    }
    PlayerListStart start = {.source = list->query, .position = (uint32_t)index, .in_order = true};
    return player_play_from(player, start);
}

static bool started(const SpokenStore *store, BrowseItem item)
{
    Bookmark bookmark;
    if (item.kind == BROWSE_ITEM_FOLDER) {
        return spoken_store_book(store, item.index, &bookmark) && !bookmark_finished(bookmark);
    }
    return spoken_store_track(store, item.index, &bookmark) && !bookmark_finished(bookmark) &&
           bookmark.position_ms > 0;
}

SpokenSummary spoken_list_summary(const Library *library, const SpokenStore *store, SpokenKind kind)
{
    SpokenSummary summary = {.present = false};
    SpokenList list;
    if (!spoken_list_shelf(&list, library, kind)) {
        return summary;
    }
    summary.present = true;
    summary.count = list.count;
    int shown = -1;
    for (uint32_t index = 0; index < list.count; index++) {
        BrowseItem item;
        if (spoken_list_item(&list, library, (int)index, &item) && started(store, item)) {
            summary.in_progress++;
            shown = shown < 0 ? (int)index : shown;
        }
    }
    ListRow row = {.valid = false};
    if (spoken_list_row(&list, library, store, shown < 0 ? 0 : shown, &row)) {
        copy(summary.title, sizeof summary.title, row.title);
        copy(summary.detail, sizeof summary.detail, row.detail);
    }
    return summary;
}
