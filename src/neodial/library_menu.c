#include "neodial/library_menu.h"

#include "core/string_builder.h"
#include "library/sort_key.h"
#include "neodial/catalog.h"
#include "neodial/chrome.h"

enum {
    ROOT_FOLDER = 0,
    THOUSAND = 1000,
    FIRST_ITEM = 1,
    BEFORE_LETTERS = 0,
    FIRST_LETTER = 1,
    AFTER_LETTERS = 27
};

typedef struct EntryInfo {
    const char *name;
    BrowseKind kind;
} EntryInfo;

static const EntryInfo ENTRIES[LIBRARY_ENTRY_COUNT] = {
    [LIBRARY_ENTRY_SONGS] = {"Songs", BROWSE_ALL_SONGS},
    [LIBRARY_ENTRY_ARTISTS] = {"Artists", BROWSE_ARTISTS},
    [LIBRARY_ENTRY_ALBUM_ARTISTS] = {"Album artists", BROWSE_ALBUM_ARTISTS},
    [LIBRARY_ENTRY_ALBUMS] = {"Albums", BROWSE_ALBUMS},
    [LIBRARY_ENTRY_GENRES] = {"Genres", BROWSE_GENRES},
    [LIBRARY_ENTRY_PLAYLISTS] = {"Playlists", BROWSE_PLAYLISTS},
    [LIBRARY_ENTRY_FOLDERS] = {"Folders", BROWSE_FOLDER},
};

static void copy_text(char *buffer, size_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text);
}

static void append_count(StringBuilder *builder, uint32_t value)
{
    if (value >= THOUSAND) {
        append_count(builder, value / THOUSAND);
        string_builder_append_char(builder, ',');
        uint32_t rest = value % THOUSAND;
        string_builder_append_char(builder, (char)('0' + rest / 100));
        string_builder_append_char(builder, (char)('0' + rest / 10 % 10));
        string_builder_append_char(builder, (char)('0' + rest % 10));
        return;
    }
    string_builder_append_unsigned(builder, value);
}

static void counted(char *buffer, size_t capacity, uint32_t value, const char *one,
                    const char *many)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    append_count(&builder, value);
    string_builder_append(&builder, value == 1 ? one : many);
}

void library_menu_open(LibraryMenu *menu)
{
    menu->depth = 1;
    menu->levels[0] = (LibraryLevel){.menu = true, .count = LIBRARY_ENTRY_COUNT, .selected = 0};
    copy_text(menu->levels[0].title, sizeof menu->levels[0].title, "Library");
}

LibraryLevel *library_menu_top(LibraryMenu *menu)
{
    return &menu->levels[menu->depth - 1];
}

LibraryTotals library_menu_totals(const Library *library)
{
    return (LibraryTotals){
        .songs = browse_count(library, browse_root_query(BROWSE_ALL_SONGS)),
        .artists = browse_count(library, browse_root_query(BROWSE_ARTISTS)),
        .albums = browse_count(library, browse_root_query(BROWSE_ALBUMS)),
        .playlists = browse_count(library, browse_root_query(BROWSE_PLAYLISTS)),
    };
}

static void entry_row(const Library *library, int index, ListRow *row)
{
    const EntryInfo *entry = &ENTRIES[index];
    copy_text(row->title, sizeof row->title, entry->name);
    if (entry->kind == BROWSE_FOLDER) {
        return;
    }
    StringBuilder value = string_builder_make(row->value, sizeof row->value);
    append_count(&value, browse_count(library, browse_root_query(entry->kind)));
}

static void group_row(const Library *library, BrowseItem item, ListRow *row)
{
    LibraryGroup group;
    if (!library_read_group(library, item.group, item.index, &group)) {
        return;
    }
    catalog_string(library, group.name, row->title, sizeof row->title);
    if (item.group == LIBRARY_PLAYLISTS) {
        counted(row->detail, sizeof row->detail, group.link_count, " SONG", " SONGS");
    } else {
        counted(row->detail, sizeof row->detail, group.link_count, " ALBUM", " ALBUMS");
    }
}

static void album_row(const Library *library, BrowseItem item, ListRow *row)
{
    CatalogAlbum album;
    if (!catalog_album(library, item.index, &album)) {
        return;
    }
    copy_text(row->title, sizeof row->title, album.title);
    char year[8] = "";
    if (album.year != 0) {
        StringBuilder builder = string_builder_make(year, sizeof year);
        string_builder_append_unsigned(&builder, album.year);
    }
    catalog_join(row->detail, sizeof row->detail, album.artist, year);
}

static bool in_folders(BrowseQuery query)
{
    return query.kind == BROWSE_FOLDER || query.kind == BROWSE_FOLDER_TRACKS;
}

static void track_row(const Library *library, BrowseQuery query, BrowseItem item, int playing_track,
                      ListRow *row)
{
    CatalogTrack track;
    if (!catalog_track(library, item.index, &track)) {
        return;
    }
    if (in_folders(query)) {
        char detail[ROW_VALUE_BYTES];
        BrowseText text = {row->title, sizeof row->title, detail, sizeof detail};
        (void)browse_item_text(library, query, item, text);
    } else {
        copy_text(row->title, sizeof row->title, track.title);
    }
    if (query.kind == BROWSE_ALBUM_TRACKS) {
        copy_text(row->detail, sizeof row->detail, track.artist);
    } else {
        catalog_join(row->detail, sizeof row->detail, track.artist, track.album_title);
    }
    chrome_minutes_seconds(row->value, track.duration_ms);
    row->marked = item.index == playing_track;
}

static void folder_row(const Library *library, BrowseQuery query, BrowseItem item, ListRow *row)
{
    char unused[ROW_VALUE_BYTES];
    BrowseText text = {row->title, sizeof row->title, unused, sizeof unused};
    (void)browse_item_text(library, query, item, text);
    LibraryFolder folder;
    if (!library_read_folder(library, item.index, &folder)) {
        return;
    }
    StringBuilder detail = string_builder_make(row->detail, sizeof row->detail);
    if (folder.subfolder_count > 0) {
        append_count(&detail, folder.subfolder_count);
        string_builder_append(&detail, folder.subfolder_count == 1 ? " FOLDER" : " FOLDERS");
    }
    if (folder.track_count > 0) {
        string_builder_append(&detail, folder.subfolder_count > 0 ? " \xC2\xB7 " : "");
        append_count(&detail, folder.track_count);
        string_builder_append(&detail, folder.track_count == 1 ? " SONG" : " SONGS");
    }
    copy_text(row->value, sizeof row->value, "\xE2\x80\xBA");
}

bool library_menu_row(const LibraryLevel *level, const Library *library, int index,
                      int playing_track, ListRow *row)
{
    if (level->menu) {
        if (index < 0 || index >= LIBRARY_ENTRY_COUNT) {
            return false;
        }
        entry_row(library, index, row);
        return true;
    }
    if (index == LIBRARY_MENU_BACK_ROW) {
        copy_text(row->title, sizeof row->title, "\xE2\x80\xB9 Back");
        row->dim = true;
        return true;
    }
    BrowseItem item;
    if (!browse_item(library, level->query, (uint32_t)(index - 1), &item)) {
        return false;
    }
    switch (item.kind) {
    case BROWSE_ITEM_GROUP:
        group_row(library, item, row);
        break;
    case BROWSE_ITEM_ALBUM:
        album_row(library, item, row);
        break;
    case BROWSE_ITEM_TRACK:
        track_row(library, level->query, item, playing_track, row);
        break;
    case BROWSE_ITEM_FOLDER:
        folder_row(library, level->query, item, row);
        break;
    }
    return true;
}

static BrowseQuery skip_lone_folder(const Library *library, BrowseQuery query)
{
    LibraryFolder folder;
    BrowseItem item;
    while (library_read_folder(library, query.subject, &folder) && folder.subfolder_count == 1 &&
           folder.track_count == 0 && browse_item(library, query, 0, &item) &&
           browse_child(query, item, &query)) {
    }
    return query;
}

static bool lists_songs(const Library *library, BrowseQuery query)
{
    LibraryFolder folder;
    switch (query.kind) {
    case BROWSE_ALL_SONGS:
    case BROWSE_ALBUM_TRACKS:
    case BROWSE_PLAYLIST_TRACKS:
    case BROWSE_GROUP_TRACKS:
    case BROWSE_FOLDER_TRACKS:
        return true;
    case BROWSE_ARTISTS:
    case BROWSE_ALBUM_ARTISTS:
    case BROWSE_GENRES:
    case BROWSE_ALBUMS:
    case BROWSE_FOLDER:
        return library_read_folder(library, query.subject, &folder) && folder.subfolder_count == 0;
    case BROWSE_GROUP_ALBUMS:
    case BROWSE_PLAYLISTS:
        break;
    }
    return false;
}

static LibraryChoice push_level(LibraryMenu *menu, const Library *library, BrowseQuery query,
                                const char *title)
{
    uint32_t count = browse_count(library, query);
    if (count == 0) {
        return LIBRARY_CHOICE_EMPTY;
    }
    if (menu->depth >= LIBRARY_MENU_DEPTH) {
        return LIBRARY_CHOICE_NONE;
    }
    LibraryLevel *level = &menu->levels[menu->depth++];
    *level = (LibraryLevel){.menu = false,
                            .plays = lists_songs(library, query),
                            .query = query,
                            .count = (int)count + 1,
                            .selected = 1};
    copy_text(level->title, sizeof level->title, title);
    return LIBRARY_CHOICE_OPENED;
}

static LibraryPick pick(LibraryChoice choice)
{
    return (LibraryPick){.choice = choice};
}

LibraryPick library_menu_choose(LibraryMenu *menu, const Library *library, int index)
{
    LibraryLevel *level = library_menu_top(menu);
    level->selected = index;
    if (level->menu) {
        if (index < 0 || index >= LIBRARY_ENTRY_COUNT) {
            return pick(LIBRARY_CHOICE_NONE);
        }
        BrowseQuery query = browse_root_query(ENTRIES[index].kind);
        if (query.kind == BROWSE_FOLDER) {
            query = skip_lone_folder(library, query);
        }
        return pick(push_level(menu, library, query, ENTRIES[index].name));
    }
    if (index == LIBRARY_MENU_BACK_ROW) {
        menu->depth--;
        return pick(LIBRARY_CHOICE_BACK);
    }
    BrowseItem item;
    uint32_t position = (uint32_t)(index - 1);
    if (!browse_item(library, level->query, position, &item)) {
        return pick(LIBRARY_CHOICE_NONE);
    }
    if (item.kind == BROWSE_ITEM_TRACK) {
        return (LibraryPick){.choice = LIBRARY_CHOICE_PLAY,
                             .source = level->query,
                             .position = position,
                             .track = item.index};
    }
    BrowseQuery child;
    if (!browse_child(level->query, item, &child)) {
        return pick(LIBRARY_CHOICE_NONE);
    }
    ListRow row = {.valid = false};
    (void)library_menu_row(level, library, index, LIBRARY_MENU_NO_TRACK, &row);
    return pick(push_level(menu, library, child, row.title));
}

bool library_menu_plays(const LibraryLevel *level)
{
    return level->plays;
}

static void append_upper(StringBuilder *builder, const char *text)
{
    for (const char *letter = text; *letter != '\0'; letter++) {
        char value = *letter;
        string_builder_append_char(builder,
                                   value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
    }
}

void library_menu_context(const LibraryLevel *level, char *buffer, size_t capacity)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    switch (level->query.kind) {
    case BROWSE_ALBUM_TRACKS:
        string_builder_append(&builder, "ALBUM \xC2\xB7 ");
        break;
    case BROWSE_PLAYLIST_TRACKS:
        string_builder_append(&builder, "PLAYLIST \xC2\xB7 ");
        break;
    case BROWSE_FOLDER:
    case BROWSE_FOLDER_TRACKS:
        string_builder_append(&builder, "FOLDER \xC2\xB7 ");
        break;
    case BROWSE_ALL_SONGS:
    case BROWSE_ARTISTS:
    case BROWSE_ALBUM_ARTISTS:
    case BROWSE_GENRES:
    case BROWSE_ALBUMS:
    case BROWSE_GROUP_ALBUMS:
    case BROWSE_PLAYLISTS:
    case BROWSE_GROUP_TRACKS:
        break;
    }
    append_upper(&builder, level->title);
}

void library_menu_label(const LibraryLevel *level, char *buffer, size_t capacity)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    append_upper(&builder, level->title);
    if (!level->menu) {
        string_builder_append(&builder, " \xC2\xB7 ");
        append_count(&builder, (uint32_t)(level->count - 1));
    }
}

bool library_menu_lettered(const LibraryLevel *level)
{
    if (level->menu) {
        return false;
    }
    switch (level->query.kind) {
    case BROWSE_ALL_SONGS:
    case BROWSE_ARTISTS:
    case BROWSE_ALBUM_ARTISTS:
    case BROWSE_GENRES:
    case BROWSE_ALBUMS:
        return true;
    case BROWSE_GROUP_ALBUMS:
    case BROWSE_ALBUM_TRACKS:
    case BROWSE_FOLDER:
    case BROWSE_PLAYLISTS:
    case BROWSE_PLAYLIST_TRACKS:
    case BROWSE_GROUP_TRACKS:
    case BROWSE_FOLDER_TRACKS:
        break;
    }
    return false;
}

static int section_at(const LibraryLevel *level, const Library *library, int index)
{
    BrowseItem item;
    char label[ROW_TEXT_BYTES];
    char detail[ROW_VALUE_BYTES];
    if (!browse_item(library, level->query, (uint32_t)(index - FIRST_ITEM), &item) ||
        !browse_item_text(library, level->query, item,
                          (BrowseText){label, sizeof label, detail, sizeof detail})) {
        return AFTER_LETTERS;
    }
    unsigned char initial = (unsigned char)sort_key_initial(label);
    if (initial < 'a') {
        return BEFORE_LETTERS;
    }
    return initial > 'z' ? AFTER_LETTERS : FIRST_LETTER + (initial - 'a');
}

static int first_reaching(const LibraryLevel *level, const Library *library, int low, int high,
                          int section)
{
    while (low <= high) {
        int middle = low + (high - low) / 2;
        if (section_at(level, library, middle) >= section) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    return low;
}

int library_menu_jump(const LibraryLevel *level, const Library *library, int selected,
                      int direction)
{
    int last = level->count - 1;
    if (selected < FIRST_ITEM) {
        return FIRST_ITEM;
    }
    int here = section_at(level, library, selected);
    if (direction > 0) {
        int next = first_reaching(level, library, selected + 1, last, here + 1);
        return next > last ? last : next;
    }
    int start = first_reaching(level, library, FIRST_ITEM, selected, here);
    if (start < selected || selected == FIRST_ITEM) {
        return start;
    }
    int previous = section_at(level, library, selected - 1);
    return first_reaching(level, library, FIRST_ITEM, selected - 1, previous);
}

char library_menu_letter(const LibraryLevel *level, const Library *library, int index)
{
    int section = section_at(level, library, index);
    if (section == BEFORE_LETTERS || section == AFTER_LETTERS) {
        return '#';
    }
    return (char)('A' + section - FIRST_LETTER);
}
