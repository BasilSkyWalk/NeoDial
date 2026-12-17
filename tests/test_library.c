#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "library/library_builder.h"
#include "neodial/library_menu.h"
#include "neodial/tracklist.h"

enum {
    BUILDER_MEMORY = 360 * 1024,
    SCRATCH_BYTES = 8 * 1024 * 1024,
    OUTPUT_BYTES = 128 * 1024,
    THREE_MINUTES = 180000,
    QUARTET_TRACKS = 4,
    BAND_TRACKS = 3,
    TRACKS = QUARTET_TRACKS + BAND_TRACKS
};

typedef struct Bytes {
    uint8_t *data;
    uint32_t size;
    uint32_t length;
} Bytes;

static Library library;
static Bytes output;

static bool bytes_read(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    Bytes *bytes = context;
    if (offset > bytes->size || length > bytes->size - offset) {
        return false;
    }
    memcpy(buffer, bytes->data + offset, length);
    return true;
}

static bool bytes_write(void *context, uint32_t offset, const void *data, uint32_t length)
{
    Bytes *bytes = context;
    if (offset > bytes->size || length > bytes->size - offset) {
        return false;
    }
    memcpy(bytes->data + offset, data, length);
    bytes->length = offset + length > bytes->length ? offset + length : bytes->length;
    return true;
}

static void add_album(LibraryBuilder *builder, const char *artist, const char *album, int count)
{
    for (int number = 1; number <= count; number++) {
        char path[96];
        char title[32];
        snprintf(path, sizeof path, "Music/%s/%s/%02d.flac", artist, album, number);
        snprintf(title, sizeof title, "%s %d", album, number);
        BuilderTrack track = {.path = path,
                              .title = title,
                              .artist = artist,
                              .album_artist = artist,
                              .album = album,
                              .genre = "Jazz",
                              .year = 1960,
                              .disc = 1,
                              .number = (uint8_t)number,
                              .duration_ms = THREE_MINUTES};
        CHECK_EQUAL(BUILDER_OK, library_builder_add_track(builder, &track));
    }
}

static void build_library(void)
{
    static uint8_t memory[BUILDER_MEMORY];
    static Bytes scratch;
    if (output.data != NULL) {
        return;
    }
    scratch = (Bytes){.data = malloc(SCRATCH_BYTES), .size = SCRATCH_BYTES};
    output = (Bytes){.data = malloc(OUTPUT_BYTES), .size = OUTPUT_BYTES};
    LibraryBuilder builder;
    library_builder_init(
        &builder, memory, sizeof memory,
        (BuilderScratch){
            .read = bytes_read, .write = bytes_write, .context = &scratch, .size = SCRATCH_BYTES});
    add_album(&builder, "Blue Quartet", "Night Moves", QUARTET_TRACKS);
    add_album(&builder, "Loud Band", "Amplifier", BAND_TRACKS);
    CHECK_EQUAL(BUILDER_OK, library_builder_begin_playlist(&builder, "Drive", "Music"));
    CHECK_EQUAL(BUILDER_OK,
                library_builder_playlist_entry(&builder, "Loud Band/Amplifier/02.flac"));
    uint32_t length = 0;
    CHECK_EQUAL(BUILDER_OK, library_builder_finish(&builder, (ByteSink){bytes_write, &output},
                                                   OUTPUT_BYTES, &length));
    CHECK_EQUAL(LIBRARY_OK, library_open(&library, (ByteSource){bytes_read, &output}, length));
    free(scratch.data);
}

static ListRow row_of(const LibraryMenu *menu, int index)
{
    ListRow row = {.valid = false};
    CHECK(library_menu_row(&menu->levels[menu->depth - 1], &library, index, LIBRARY_MENU_NO_TRACK,
                           &row));
    return row;
}

static LibraryMenu opened(void)
{
    build_library();
    LibraryMenu menu;
    library_menu_open(&menu);
    return menu;
}

static void the_menu_lists_every_way_in_with_counts(void)
{
    LibraryMenu menu = opened();
    CHECK_EQUAL(LIBRARY_ENTRY_COUNT, menu.levels[0].count);
    ListRow songs = row_of(&menu, LIBRARY_ENTRY_SONGS);
    CHECK(strcmp(songs.title, "Songs") == 0);
    CHECK(strcmp(songs.value, "7") == 0);
    CHECK(strcmp(row_of(&menu, LIBRARY_ENTRY_FOLDERS).title, "Folders") == 0);
    LibraryTotals totals = library_menu_totals(&library);
    CHECK_EQUAL(TRACKS, totals.songs);
    CHECK_EQUAL(2, totals.artists);
    CHECK_EQUAL(2, totals.albums);
    CHECK_EQUAL(1, totals.playlists);
}

static void a_list_opens_on_its_first_item_under_a_back_row(void)
{
    LibraryMenu menu = opened();
    CHECK_EQUAL(LIBRARY_CHOICE_OPENED,
                library_menu_choose(&menu, &library, LIBRARY_ENTRY_ARTISTS).choice);
    CHECK_EQUAL(2, menu.depth);
    CHECK_EQUAL(3, menu.levels[1].count);
    CHECK_EQUAL(1, menu.levels[1].selected);
    CHECK(strcmp(row_of(&menu, LIBRARY_MENU_BACK_ROW).title, "\xE2\x80\xB9 Back") == 0);
    CHECK(strcmp(row_of(&menu, 1).title, "Blue Quartet") == 0);
    CHECK(strcmp(row_of(&menu, 1).detail, "1 ALBUM") == 0);
    char label[64];
    library_menu_label(&menu.levels[1], label, sizeof label);
    CHECK(strcmp(label, "ARTISTS \xC2\xB7 2") == 0);
}

static void back_returns_to_where_you_were(void)
{
    LibraryMenu menu = opened();
    (void)library_menu_choose(&menu, &library, LIBRARY_ENTRY_ALBUMS);
    CHECK_EQUAL(LIBRARY_CHOICE_BACK, library_menu_choose(&menu, &library, 0).choice);
    CHECK_EQUAL(1, menu.depth);
    CHECK_EQUAL(LIBRARY_ENTRY_ALBUMS, menu.levels[0].selected);
}

static void an_artist_leads_to_albums_then_songs_that_play(void)
{
    LibraryMenu menu = opened();
    (void)library_menu_choose(&menu, &library, LIBRARY_ENTRY_ARTISTS);
    CHECK_EQUAL(LIBRARY_CHOICE_OPENED, library_menu_choose(&menu, &library, 2).choice);
    CHECK(strcmp(row_of(&menu, 1).title, "Amplifier") == 0);
    CHECK_EQUAL(LIBRARY_CHOICE_OPENED, library_menu_choose(&menu, &library, 1).choice);
    CHECK_EQUAL(4, menu.depth);
    CHECK_EQUAL(BAND_TRACKS + 1, menu.levels[3].count);
    CHECK(library_menu_plays(&menu.levels[3]));
    ListRow second = row_of(&menu, 2);
    CHECK(strcmp(second.title, "Amplifier 2") == 0);
    CHECK(strcmp(second.value, "3:00") == 0);
    LibraryPick pick = library_menu_choose(&menu, &library, 2);
    CHECK_EQUAL(LIBRARY_CHOICE_PLAY, pick.choice);
    CHECK_EQUAL(BROWSE_ALBUM_TRACKS, pick.source.kind);
    CHECK_EQUAL(1, pick.position);
    char context[64];
    library_menu_context(&menu.levels[3], context, sizeof context);
    CHECK(strcmp(context, "ALBUM \xC2\xB7 AMPLIFIER") == 0);
}

static void songs_play_from_the_one_picked(void)
{
    LibraryMenu menu = opened();
    (void)library_menu_choose(&menu, &library, LIBRARY_ENTRY_SONGS);
    CHECK_EQUAL(TRACKS + 1, menu.levels[1].count);
    LibraryPick pick = library_menu_choose(&menu, &library, 3);
    CHECK_EQUAL(LIBRARY_CHOICE_PLAY, pick.choice);
    CHECK_EQUAL(BROWSE_ALL_SONGS, pick.source.kind);
    CHECK_EQUAL(2, pick.position);
}

static void the_playing_song_is_marked(void)
{
    LibraryMenu menu = opened();
    (void)library_menu_choose(&menu, &library, LIBRARY_ENTRY_SONGS);
    LibraryPick pick = library_menu_choose(&menu, &library, 1);
    ListRow row = {.valid = false};
    CHECK(library_menu_row(&menu.levels[1], &library, 1, pick.track, &row));
    CHECK(row.marked);
    ListRow other = {.valid = false};
    CHECK(library_menu_row(&menu.levels[1], &library, 2, pick.track, &other));
    CHECK(!other.marked);
}

static void folders_skip_a_lone_top_folder_and_reach_files(void)
{
    LibraryMenu menu = opened();
    CHECK_EQUAL(LIBRARY_CHOICE_OPENED,
                library_menu_choose(&menu, &library, LIBRARY_ENTRY_FOLDERS).choice);
    CHECK(strcmp(row_of(&menu, 1).title, "Blue Quartet") == 0);
    CHECK(strcmp(row_of(&menu, 1).detail, "1 FOLDER") == 0);
    CHECK_EQUAL(LIBRARY_CHOICE_OPENED, library_menu_choose(&menu, &library, 1).choice);
    CHECK_EQUAL(LIBRARY_CHOICE_OPENED, library_menu_choose(&menu, &library, 1).choice);
    CHECK(library_menu_plays(&menu.levels[menu.depth - 1]));
    CHECK(strcmp(row_of(&menu, 1).title, "01") == 0);
    LibraryPick pick = library_menu_choose(&menu, &library, 1);
    CHECK_EQUAL(LIBRARY_CHOICE_PLAY, pick.choice);
    CHECK_EQUAL(BROWSE_FOLDER, pick.source.kind);
}

static void playlists_open_their_songs(void)
{
    LibraryMenu menu = opened();
    (void)library_menu_choose(&menu, &library, LIBRARY_ENTRY_PLAYLISTS);
    CHECK(strcmp(row_of(&menu, 1).title, "Drive") == 0);
    CHECK(strcmp(row_of(&menu, 1).detail, "1 SONG") == 0);
    CHECK_EQUAL(LIBRARY_CHOICE_OPENED, library_menu_choose(&menu, &library, 1).choice);
    CHECK(strcmp(row_of(&menu, 1).title, "Amplifier 2") == 0);
    CHECK_EQUAL(LIBRARY_CHOICE_PLAY, library_menu_choose(&menu, &library, 1).choice);
}

static void a_fast_spin_jumps_a_letter_at_a_time(void)
{
    LibraryMenu menu = opened();
    (void)library_menu_choose(&menu, &library, LIBRARY_ENTRY_SONGS);
    const LibraryLevel *songs = &menu.levels[1];
    CHECK(library_menu_lettered(songs));
    CHECK_EQUAL('A', library_menu_letter(songs, &library, 1));
    CHECK_EQUAL(4, library_menu_jump(songs, &library, 1, 1));
    CHECK_EQUAL('N', library_menu_letter(songs, &library, 4));
    CHECK_EQUAL(TRACKS, library_menu_jump(songs, &library, 4, 1));
    CHECK_EQUAL(4, library_menu_jump(songs, &library, TRACKS, -1));
    CHECK_EQUAL(1, library_menu_jump(songs, &library, 4, -1));
    CHECK_EQUAL(1, library_menu_jump(songs, &library, 2, -1));
    CHECK_EQUAL(1, library_menu_jump(songs, &library, 1, -1));
    CHECK_EQUAL(1, library_menu_jump(songs, &library, LIBRARY_MENU_BACK_ROW, 1));
}

static void lists_in_their_own_order_have_no_letters(void)
{
    LibraryMenu menu = opened();
    CHECK(!library_menu_lettered(&menu.levels[0]));
    (void)library_menu_choose(&menu, &library, LIBRARY_ENTRY_ALBUMS);
    CHECK(library_menu_lettered(&menu.levels[1]));
    (void)library_menu_choose(&menu, &library, 1);
    CHECK(!library_menu_lettered(&menu.levels[2]));
}

static TrackList first_album(void)
{
    build_library();
    uint16_t album = 0;
    CHECK(catalog_index_at(&library, browse_root_query(BROWSE_ALBUMS), 0, &album));
    TrackList list;
    tracklist_open_album(&list, &library, album);
    return list;
}

static void an_album_opens_on_its_first_song_under_a_back_row(void)
{
    TrackList list = first_album();
    CHECK_EQUAL((int)catalog_count(&library, list.query), list.tracks);
    CHECK_EQUAL(list.tracks + 1, list.list.count);
    CHECK(!tracklist_on_back(&list));
    CHECK_EQUAL(0, tracklist_track_position(&list));
    const TrackRow *row = &list.rows[list.list.selected - list.window_first];
    CHECK(row->valid);
    CHECK(strcmp(row->track.title + strlen(row->track.title) - 2, " 1") == 0);
    CHECK(!list.rows[list.list.selected - 1 - list.window_first].valid);
}

static void turning_up_reaches_back_then_wraps_and_down_picks_later_songs(void)
{
    TrackList list = first_album();
    pointer_list_turn(&list.list, -1);
    CHECK(tracklist_on_back(&list));
    pointer_list_turn(&list.list, -1);
    CHECK(!tracklist_on_back(&list));
    CHECK_EQUAL((uint32_t)list.tracks - 1, tracklist_track_position(&list));
    pointer_list_turn(&list.list, 1);
    CHECK(tracklist_on_back(&list));
    pointer_list_turn(&list.list, 3);
    CHECK(!tracklist_on_back(&list));
    CHECK_EQUAL(2, tracklist_track_position(&list));
    tracklist_prepare(&list, &library);
    const TrackRow *row = &list.rows[list.list.selected - list.window_first];
    CHECK(strcmp(row->track.title + strlen(row->track.title) - 2, " 3") == 0);
}

int main(void)
{
    CHECK_RUN(the_menu_lists_every_way_in_with_counts,
              a_list_opens_on_its_first_item_under_a_back_row, back_returns_to_where_you_were,
              an_artist_leads_to_albums_then_songs_that_play, songs_play_from_the_one_picked,
              the_playing_song_is_marked, folders_skip_a_lone_top_folder_and_reach_files,
              playlists_open_their_songs, a_fast_spin_jumps_a_letter_at_a_time,
              lists_in_their_own_order_have_no_letters,
              an_album_opens_on_its_first_song_under_a_back_row,
              turning_up_reaches_back_then_wraps_and_down_picks_later_songs);
}
