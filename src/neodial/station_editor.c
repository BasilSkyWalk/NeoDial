#include "neodial/station_editor.h"

#include "core/string_builder.h"
#include "library/library_browse.h"

enum {
    BACK_ROW = 0,
    FIRST_ROW = 1,
    ACTION_SHOW = 1,
    ACTION_MOVE = 2,
    ACTION_REMOVE = 3,
    KIND_GENRE = 1,
    KIND_DECADE = 2,
    KIND_ARTIST = 3,
    KIND_ROWS = 4,
    HOUR = 3600
};

static const char BACK[] = "\xE2\x80\xB9 Back";

void station_editor_init(StationEditor *editor, Stations *stations, const Library *library,
                         StationTotals *totals, StationFileProgress progress)
{
    *editor = (StationEditor){.stations = stations,
                              .library = library,
                              .totals = totals,
                              .progress = progress,
                              .moving = -1};
}

static int list_rows(const StationEditor *editor)
{
    return editor->stations->count + (editor->stations->count < STATIONS_MOST ? 2 : 1);
}

void station_editor_open(StationEditor *editor)
{
    editor->moving = -1;
    row_list_open(&editor->list, list_rows(editor), editor->stations->count > 0 ? FIRST_ROW : 0,
                  false);
}

RowList *station_editor_rows(StationEditor *editor, EditorPage page)
{
    switch (page) {
    case EDITOR_LIST:
        return &editor->list;
    case EDITOR_ACTIONS:
    case EDITOR_KINDS:
        return &editor->menu;
    case EDITOR_PICK:
        return &editor->pick;
    }
    return &editor->list;
}

static void copy_text(char *buffer, uint32_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text);
}

static void append_length(StringBuilder *builder, uint32_t seconds)
{
    if (seconds >= HOUR) {
        string_builder_append_unsigned(builder, seconds / HOUR);
        string_builder_append(builder, " H");
    } else {
        string_builder_append_unsigned(builder, seconds / 60);
        string_builder_append(builder, " MIN");
    }
}

static int visible_count(const Stations *stations)
{
    int band[STATIONS_MOST];
    return stations_visible(stations, band);
}

static bool list_row(void *context, int index, ListRow *row)
{
    const StationEditor *editor = context;
    const Stations *stations = editor->stations;
    if (index == BACK_ROW) {
        copy_text(row->title, sizeof row->title, BACK);
        return true;
    }
    if (index > stations->count) {
        copy_text(row->title, sizeof row->title, "+ Add a station");
        return index == stations->count + 1 && stations->count < STATIONS_MOST;
    }
    const Station *station = &stations->list[index - 1];
    copy_text(row->title, sizeof row->title, station->name);
    StringBuilder detail = string_builder_make(row->detail, sizeof row->detail);
    string_builder_append(&detail, station->added  ? "ADDED BY YOU \xC2\xB7 "
                                   : station->mine ? "YOUR PLAYLIST \xC2\xB7 "
                                                   : "AUTOMATIC \xC2\xB7 ");
    append_length(&detail, station->seconds);
    copy_text(row->value, sizeof row->value, station->hidden ? "Off" : "On");
    row->marked = editor->moving == index - 1;
    return true;
}

static bool action_row(const StationEditor *editor, int index, ListRow *row)
{
    const Station *station = &editor->stations->list[editor->chosen];
    switch (index) {
    case BACK_ROW:
        copy_text(row->title, sizeof row->title, BACK);
        return true;
    case ACTION_SHOW:
        copy_text(row->title, sizeof row->title,
                  station->hidden ? "Show on the band" : "Hide from the band");
        return true;
    case ACTION_MOVE:
        copy_text(row->title, sizeof row->title, "Move");
        return true;
    case ACTION_REMOVE:
        copy_text(row->title, sizeof row->title, "Remove");
        return station->added;
    default:
        return false;
    }
}

static uint32_t kind_count(const StationEditor *editor, int index)
{
    if (index == KIND_GENRE) {
        return browse_count(editor->library, browse_root_query(BROWSE_GENRES));
    }
    if (index == KIND_DECADE) {
        return (uint32_t)editor->decade_count;
    }
    return browse_count(editor->library, browse_root_query(BROWSE_ARTISTS));
}

static bool kind_row(const StationEditor *editor, int index, ListRow *row)
{
    static const char *const NAMES[] = {"", "Genre", "Decade", "Artist"};
    if (index == BACK_ROW) {
        copy_text(row->title, sizeof row->title, BACK);
        return true;
    }
    if (index >= KIND_ROWS) {
        return false;
    }
    copy_text(row->title, sizeof row->title, NAMES[index]);
    StringBuilder detail = string_builder_make(row->detail, sizeof row->detail);
    string_builder_append_unsigned(&detail, kind_count(editor, index));
    string_builder_append(&detail, " ON THE CARD");
    return true;
}

uint32_t station_editor_artist_seconds(const Library *library, uint16_t artist)
{
    BrowseQuery query = {
        .kind = BROWSE_GROUP_TRACKS, .group = LIBRARY_ARTISTS, .subject = artist, .artist = artist};
    uint32_t count = browse_count(library, query);
    uint32_t seconds = 0;
    for (uint32_t position = 0; position < count; position++) {
        BrowseItem item;
        LibraryTrack track;
        if (browse_item(library, query, position, &item) &&
            library_read_track(library, item.index, &track) && track.artist == artist) {
            seconds += track.duration_ms / 1000;
        }
    }
    return seconds;
}

static uint32_t genre_seconds(const StationEditor *editor, const Station *value)
{
    if (value->subject >= STATIONS_GROUPS_MOST ||
        stations_same_text(value->name, STATIONS_UNKNOWN_GENRE)) {
        return 0;
    }
    return editor->totals->genres[value->subject];
}

static bool pick_value(const StationEditor *editor, int position, Station *value)
{
    BrowseItem item;
    *value = (Station){.rule = editor->kind, .mine = true, .added = true};
    if (editor->kind == STATION_DECADE) {
        if (position < 0 || position >= editor->decade_count) {
            return false;
        }
        value->subject = editor->decades[position];
        value->seconds = editor->totals->decades[value->subject];
        return station_name(value, editor->library);
    }
    BrowseKind kind = editor->kind == STATION_GENRE ? BROWSE_GENRES : BROWSE_ARTISTS;
    if (position < 0 ||
        !browse_item(editor->library, browse_root_query(kind), (uint32_t)position, &item)) {
        return false;
    }
    value->subject = item.index;
    if (!station_name(value, editor->library)) {
        return false;
    }
    value->seconds = editor->kind == STATION_GENRE
                         ? genre_seconds(editor, value)
                         : station_editor_artist_seconds(editor->library, item.index);
    return true;
}

static bool pick_row(const StationEditor *editor, int index, ListRow *row)
{
    if (index == BACK_ROW) {
        copy_text(row->title, sizeof row->title, BACK);
        return true;
    }
    Station value;
    if (!pick_value(editor, index - 1, &value)) {
        return false;
    }
    bool on_band = stations_find(editor->stations, value.rule, value.subject) >= 0;
    copy_text(row->title, sizeof row->title, value.name);
    StringBuilder detail = string_builder_make(row->detail, sizeof row->detail);
    append_length(&detail, value.seconds);
    if (on_band) {
        string_builder_append(&detail, " \xC2\xB7 ON THE BAND");
    }
    row->dim = on_band || value.seconds < STATIONS_MIN_SECONDS;
    return true;
}

static bool editor_row(void *context, int index, ListRow *row)
{
    const StationEditor *editor = context;
    return editor->chosen >= 0 ? action_row(editor, index, row) : kind_row(editor, index, row);
}

static bool picked_row(void *context, int index, ListRow *row)
{
    return pick_row(context, index, row);
}

void station_editor_prepare(StationEditor *editor, EditorPage page)
{
    switch (page) {
    case EDITOR_LIST:
        row_list_prepare(&editor->list, list_row, editor);
        return;
    case EDITOR_ACTIONS:
    case EDITOR_KINDS:
        row_list_prepare(&editor->menu, editor_row, editor);
        return;
    case EDITOR_PICK:
        row_list_prepare(&editor->pick, picked_row, editor);
        return;
    }
}

static void count_music(StationEditor *editor)
{
    if (editor->counted) {
        return;
    }
    stations_count_music(editor->library, editor->totals);
    editor->decade_count = 0;
    for (int decade = STATIONS_DECADES_MOST - 1; decade >= 0; decade--) {
        if (editor->totals->decades[decade] > 0) {
            editor->decades[editor->decade_count++] = (uint16_t)decade;
        }
    }
    editor->counted = true;
}

bool station_editor_turn(StationEditor *editor, EditorPage page, int direction)
{
    if (page != EDITOR_LIST || editor->moving < 0) {
        row_list_turn(station_editor_rows(editor, page), direction);
        return false;
    }
    int to = editor->moving + (direction > 0 ? 1 : -1);
    if (!stations_move(editor->stations, editor->moving, to)) {
        return false;
    }
    editor->moving = to;
    row_list_turn(&editor->list, direction > 0 ? 1 : -1);
    row_list_refresh(&editor->list);
    return true;
}

bool station_editor_drop(StationEditor *editor)
{
    if (editor->moving < 0) {
        return false;
    }
    editor->moving = -1;
    row_list_refresh(&editor->list);
    return station_file_save(editor->library, editor->stations);
}

static EditorOutcome outcome(EditorStep step, EditorPage page, bool band_changed, const char *toast)
{
    return (EditorOutcome){
        .step = step, .page = page, .band_changed = band_changed, .toast = toast};
}

static EditorOutcome back_to_list(StationEditor *editor, int selected, const char *toast)
{
    row_list_open(&editor->list, list_rows(editor), selected, false);
    return outcome(EDITOR_TO_LIST, EDITOR_LIST, true, toast);
}

static EditorOutcome list_ok(StationEditor *editor)
{
    int selected = editor->list.list.selected;
    if (editor->moving >= 0) {
        bool saved = station_editor_drop(editor);
        return outcome(EDITOR_STAY, EDITOR_LIST, true, saved ? NULL : "Couldn't save that");
    }
    if (selected == BACK_ROW) {
        return outcome(EDITOR_BACK, EDITOR_LIST, false, NULL);
    }
    if (selected <= editor->stations->count) {
        editor->chosen = selected - 1;
        int rows = editor->stations->list[editor->chosen].added ? 4 : 3;
        row_list_open(&editor->menu, rows, ACTION_SHOW, false);
        return outcome(EDITOR_PUSH, EDITOR_ACTIONS, false, NULL);
    }
    count_music(editor);
    editor->chosen = -1;
    row_list_open(&editor->menu, KIND_ROWS, KIND_GENRE, false);
    return outcome(EDITOR_PUSH, EDITOR_KINDS, false, NULL);
}

static bool last_on_band(const StationEditor *editor, const Station *station)
{
    return !station->hidden && visible_count(editor->stations) <= 1;
}

static EditorOutcome action_ok(StationEditor *editor)
{
    Station *station = &editor->stations->list[editor->chosen];
    int row = editor->chosen + 1;
    switch (editor->menu.list.selected) {
    case ACTION_SHOW:
        if (last_on_band(editor, station)) {
            return outcome(EDITOR_STAY, EDITOR_ACTIONS, false, "Keep at least one station");
        }
        station->hidden = !station->hidden;
        if (!station_file_save(editor->library, editor->stations)) {
            station->hidden = !station->hidden;
            return outcome(EDITOR_STAY, EDITOR_ACTIONS, false, "Couldn't save that");
        }
        return back_to_list(editor, row,
                            station->hidden ? "Hidden from the band" : "Back on the band");
    case ACTION_MOVE: {
        EditorOutcome moved = back_to_list(editor, row, NULL);
        editor->moving = editor->chosen;
        moved.band_changed = false;
        return moved;
    }
    case ACTION_REMOVE: {
        if (last_on_band(editor, station)) {
            return outcome(EDITOR_STAY, EDITOR_ACTIONS, false, "Keep at least one station");
        }
        Station removed = *station;
        (void)stations_remove(editor->stations, editor->chosen);
        if (!station_file_save(editor->library, editor->stations)) {
            for (int at = editor->stations->count; at > editor->chosen; at--) {
                editor->stations->list[at] = editor->stations->list[at - 1];
            }
            editor->stations->list[editor->chosen] = removed;
            editor->stations->count++;
            return outcome(EDITOR_STAY, EDITOR_ACTIONS, false, "Couldn't save that");
        }
        return back_to_list(editor, row > editor->stations->count ? row - 1 : row, "Removed");
    }
    default:
        return outcome(EDITOR_BACK, EDITOR_ACTIONS, false, NULL);
    }
}

static EditorOutcome kind_ok(StationEditor *editor)
{
    static const StationRule KINDS[] = {STATION_EVERYTHING, STATION_GENRE, STATION_DECADE,
                                        STATION_ARTIST};
    int selected = editor->menu.list.selected;
    if (selected == BACK_ROW || selected >= KIND_ROWS) {
        return outcome(EDITOR_BACK, EDITOR_KINDS, false, NULL);
    }
    uint32_t count = kind_count(editor, selected);
    if (count == 0) {
        return outcome(EDITOR_STAY, EDITOR_KINDS, false, "None on the card");
    }
    editor->kind = KINDS[selected];
    row_list_open(&editor->pick, (int)count + 1, FIRST_ROW, false);
    return outcome(EDITOR_PUSH, EDITOR_PICK, false, NULL);
}

static EditorOutcome pick_ok(StationEditor *editor)
{
    int selected = editor->pick.list.selected;
    Station value;
    if (selected == BACK_ROW || !pick_value(editor, selected - 1, &value)) {
        return outcome(EDITOR_BACK, EDITOR_PICK, false, NULL);
    }
    if (stations_find(editor->stations, value.rule, value.subject) >= 0) {
        return outcome(EDITOR_STAY, EDITOR_PICK, false, "Already on the band");
    }
    if (value.seconds < STATIONS_MIN_SECONDS) {
        return outcome(EDITOR_STAY, EDITOR_PICK, false, "Not enough music for a station");
    }
    if (!station_file_add(editor->library, editor->stations, value, editor->progress)) {
        return outcome(EDITOR_STAY, EDITOR_PICK, false, "Couldn't add that");
    }
    int added = editor->stations->count - 1;
    EditorOutcome result = back_to_list(editor, added + 1, NULL);
    editor->moving = added;
    return result;
}

EditorOutcome station_editor_ok(StationEditor *editor, EditorPage page)
{
    switch (page) {
    case EDITOR_LIST:
        return list_ok(editor);
    case EDITOR_ACTIONS:
        return action_ok(editor);
    case EDITOR_KINDS:
        return kind_ok(editor);
    case EDITOR_PICK:
        return pick_ok(editor);
    }
    return outcome(EDITOR_STAY, page, false, NULL);
}

void station_editor_label(const StationEditor *editor, EditorPage page, char *buffer,
                          uint32_t capacity)
{
    StringBuilder label = string_builder_make(buffer, capacity);
    switch (page) {
    case EDITOR_LIST:
        string_builder_append(&label, "SETTINGS \xC2\xB7 RADIO STATIONS");
        return;
    case EDITOR_ACTIONS:
        string_builder_append(&label, "STATION \xC2\xB7 ");
        for (const char *letter = editor->stations->list[editor->chosen].name; *letter != '\0';
             letter++) {
            char value = *letter;
            string_builder_append_char(&label,
                                       value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
        }
        return;
    case EDITOR_KINDS:
        string_builder_append(&label, "ADD A STATION");
        return;
    case EDITOR_PICK:
        string_builder_append(&label, editor->kind == STATION_GENRE    ? "ADD \xC2\xB7 GENRE"
                                      : editor->kind == STATION_DECADE ? "ADD \xC2\xB7 DECADE"
                                                                       : "ADD \xC2\xB7 ARTIST");
        return;
    }
}

const char *station_editor_hint(const StationEditor *editor, EditorPage page)
{
    if (page == EDITOR_LIST && editor->moving >= 0) {
        return "TURN MOVES IT \xC2\xB7 OK DROPS IT";
    }
    if (page == EDITOR_PICK) {
        return "OK ADDS IT \xC2\xB7 HOLD OK FOR HOME";
    }
    return "OK OPENS \xC2\xB7 HOLD OK FOR HOME";
}
