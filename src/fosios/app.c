#include "app/app.h"

#include <stddef.h>

#include "app/startup.h"
#include "core/resident.h"
#include "core/string_builder.h"
#include "engine/album_colors.h"
#include "engine/card_files.h"
#include "engine/cover_cache.h"
#include "engine/equalizer_store.h"
#include "engine/library_rescan.h"
#include "engine/library_store.h"
#include "engine/player.h"
#include "engine/settings_store.h"
#include "fosios/catalog.h"
#include "fosios/chrome.h"
#include "fosios/cover.h"
#include "fosios/home.h"
#include "fosios/home_view.h"
#include "fosios/input.h"
#include "fosios/motion.h"
#include "fosios/now_playing.h"
#include "fosios/palette.h"
#include "fosios/playlists.h"
#include "fosios/shelf.h"
#include "fosios/station_player.h"
#include "fosios/tracklist.h"
#include "fosios/tuner.h"
#include "gfx/strip_renderer.h"
#include "hal/audio.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/input.h"
#include "hal/power.h"
#include "hal/system.h"
#include "hal/time.h"
#include "radio/band.h"
#include "radio/station_file.h"

enum {
    SCREEN_WIDTH = HAL_DISPLAY_SHORT_SIDE,
    SCREEN_HEIGHT = HAL_DISPLAY_LONG_SIDE,
    STRIP_HEIGHT = 16,
    INFO_REFRESH_MS = 500,
    STACK_DEPTH = 5,
    HOME_PLAYING_SLOT = 8,
    HOME_SHELF_SLOT = 9,
    RADIO_SLOT = 10,
    SEEK_APPLY_MS = 200,
    NO_ALBUM = -1
};

typedef enum ScreenKind {
    SCREEN_HOME,
    SCREEN_SHELF,
    SCREEN_PLAYLISTS,
    SCREEN_TRACKS,
    SCREEN_NOW_PLAYING,
    SCREEN_RADIO,
    SCREEN_SOURCE
} ScreenKind;

typedef struct Toast {
    const char *text;
    uint32_t until_ms;
} Toast;

typedef struct FosiosApp {
    const Palette *palette;
    Input input;
    Home home;
    HomeView view;
    ScreenKind stack[STACK_DEPTH];
    int depth;
    ScreenKind leaving;
    HomeSource opened;
    Shelf shelf;
    int shelf_position;
    Playlists playlists;
    TrackList tracks;
    NowPlaying now_playing;
    PlayQueueCursor cursors[NOW_PLAYING_AROUND];
    int around_track;
    char context[CATALOG_TEXT_BYTES + 16];
    char format[24];
    int32_t seek_pending_ms;
    uint32_t seek_applied_ms;
    CoverArt shelf_art;
    CoverArt tracks_art;
    int full_album;
    CoverCache covers;
    AlbumColors colors;
    uint16_t color_scratch[ALBUM_COLORS_SCRATCH_PIXELS];
    uint32_t colors_done;
    uint32_t colors_total;
    Stations stations;
    int band[STATIONS_MOST];
    int band_count;
    Tuner tuner;
    TunerSong song;
    uint32_t song_started_ms;
    StationCursor preview;
    StationPlayer radio;
    uint32_t stations_done;
    uint32_t stations_total;
    Slide slide;
    Toast toast;
    uint32_t volume_until_ms;
    uint32_t now_ms;
    uint32_t last_frame_ms;
    uint32_t last_activity_ms;
    uint32_t info_refreshed_ms;
    bool display_on;
    bool lit;
    bool reduce_motion;
    bool dirty;
    bool rescan_wanted;
    uint32_t scanned_tracks;
    SettingsStore settings;
    EqualizerStore equalizer;
    LibraryStore library;
    Player player;
    FrameStats frame_stats;
} FosiosApp;

static const char FOSIOS_SETTINGS_PATH[] = "/.echo/fosios.bin";

const CardFile INTERFACE_CARD_FILES[] = {
    {FOSIOS_SETTINGS_PATH, CARD_FILE_SMALL_BYTES},
};
const uint32_t INTERFACE_CARD_FILE_COUNT =
    sizeof INTERFACE_CARD_FILES / sizeof INTERFACE_CARD_FILES[0];

static FosiosApp app;
static Color strip_pixels[SCREEN_WIDTH * STRIP_HEIGHT];

static void start_up(void);

ECHO_STARTUP_ENTRY const AppStartup APP_STARTUP = {
    .magic = APP_STARTUP_MAGIC, .start = start_up, .read_equalizer = equalizer_store_read_file};

const AppStartup *app_startup_borrow(void)
{
    const AppStartup *startup = hal_system_load_startup();
    if (startup != NULL && startup->magic == APP_STARTUP_MAGIC) {
        return startup;
    }
    hal_system_release_startup();
    return NULL;
}

void app_startup_return(void)
{
    hal_system_release_startup();
}

static bool run_start_up(void)
{
    const AppStartup *startup = app_startup_borrow();
    if (startup == NULL) {
        return false;
    }
    startup->start();
    app_startup_return();
    return true;
}

static PlayerStatus playback(void)
{
    return player_status(&app.player);
}

static bool has_track(void)
{
    return playback().has_track;
}

static const Library *library(void)
{
    return &app.library.library;
}

static Color album_color(int album)
{
    Color color = cover_placeholder_color((uint32_t)album * 2654435761u);
    if (album >= 0) {
        (void)album_colors_get(&app.colors, (uint16_t)album, &color);
    }
    return color;
}

static ScreenKind top(void)
{
    return app.stack[app.depth - 1];
}

static void show_toast(const char *text)
{
    app.toast = (Toast){.text = text, .until_ms = app.now_ms + CHROME_TOAST_MS};
}

static void refresh_sources(void)
{
    bool playlists = playlists_count(library()) > 0;
    home_set_sources(&app.home, home_sources(has_track(), playlists, false, false));
}

static const char *codec_name(HalAudioCodec codec)
{
    static const char *const NAMES[] = {"",    "FLAC", "MP3", "WAV",   "ALAC",
                                        "AAC", "OPUS", "QOA", "VORBIS"};
    return (size_t)codec < sizeof NAMES / sizeof NAMES[0] ? NAMES[codec] : "";
}

static void describe_format(HalAudioFormat format, char *buffer, size_t capacity)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, codec_name(format.codec));
    if (format.bits_per_sample != 0 && format.sample_rate != 0) {
        string_builder_append_char(&builder, ' ');
        string_builder_append_unsigned(&builder, format.bits_per_sample);
        string_builder_append_char(&builder, '/');
        string_builder_append_unsigned(&builder, format.sample_rate / 1000);
        uint32_t tenths = format.sample_rate % 1000 / 100;
        if (tenths != 0) {
            string_builder_append_char(&builder, '.');
            string_builder_append_unsigned(&builder, tenths);
        }
    }
}

static void refresh_playing(void)
{
    PlayerStatus status = playback();
    HomePlaying *playing = &app.view.playing;
    playing->playing = status.state == PLAYER_PLAYING;
    playing->position_ms = status.position_ms;
    playing->duration_ms = status.duration_ms;
    describe_format(status.format, playing->format, sizeof playing->format);
    describe_format(status.format, app.format, sizeof app.format);
    CatalogTrack track;
    if (!status.has_track || !catalog_track(library(), status.track, &track)) {
        return;
    }
    StringBuilder title = string_builder_make(playing->title, sizeof playing->title);
    string_builder_append(&title, track.title);
    catalog_join(playing->detail, sizeof playing->detail, track.artist, track.album_title);
}

static void refresh_shelf(void)
{
    HomeShelf *shelf = &app.view.shelf;
    BrowseQuery albums = browse_root_query(BROWSE_ALBUMS);
    shelf->albums = catalog_count(library(), albums);
    shelf->current = (uint32_t)app.shelf_position;
    uint16_t index;
    CatalogAlbum album;
    if (shelf->albums == 0 ||
        !catalog_index_at(library(), albums, (uint32_t)app.shelf_position, &index) ||
        !catalog_album(library(), index, &album)) {
        return;
    }
    char year[8] = "";
    StringBuilder title = string_builder_make(shelf->title, sizeof shelf->title);
    string_builder_append(&title, album.title);
    if (album.year != 0) {
        StringBuilder builder = string_builder_make(year, sizeof year);
        string_builder_append_unsigned(&builder, album.year);
    }
    catalog_join(shelf->detail, sizeof shelf->detail, album.artist, year);
}

static void refresh_strip(void)
{
    BrowseQuery albums = browse_root_query(BROWSE_ALBUMS);
    uint32_t count = catalog_count(library(), albums);
    for (uint32_t position = 0; position < count && position < HOME_STRIP_ALBUMS; position++) {
        uint16_t album = 0;
        (void)catalog_index_at(library(), albums, position, &album);
        app.view.shelf.strip[position] = album_color(album);
    }
}

static void refresh_playlists(void)
{
    HomePlaylists *playlists = &app.view.playlists;
    playlists->count = playlists_count(library());
    for (uint32_t index = 0; index < HOME_PLAYLIST_ROWS; index++) {
        playlists->rows[index].valid =
            index < playlists->count &&
            playlists_read_row(library(), &app.colors, index, &playlists->rows[index]);
    }
}

static void refresh_clock_and_battery(void)
{
    HalTime time;
    StringBuilder clock = string_builder_make(app.view.clock, sizeof app.view.clock);
    if (hal_time_read(&time) && time.valid) {
        string_builder_append_char(&clock, (char)('0' + time.hour / 10));
        string_builder_append_char(&clock, (char)('0' + time.hour % 10));
        string_builder_append_char(&clock, ':');
        string_builder_append_char(&clock, (char)('0' + time.minute / 10));
        string_builder_append_char(&clock, (char)('0' + time.minute % 10));
    } else {
        string_builder_append(&clock, "--:--");
    }
    HalBattery battery = hal_power_battery();
    app.view.battery_percent = battery.known ? battery.percent : -1;
    StringBuilder level =
        string_builder_make(app.view.settings.battery, sizeof app.view.settings.battery);
    if (battery.known) {
        string_builder_append_unsigned(&level, battery.percent);
        string_builder_append_char(&level, '%');
    } else {
        string_builder_append(&level, "\xE2\x80\x94");
    }
}

static void refresh_view(void)
{
    app.info_refreshed_ms = app.now_ms;
    app.view.palette = app.palette;
    app.view.settings.bluetooth = "Off";
    app.view.settings.equalizer = "Flat";
    app.view.settings.sleep_timer = "Off";
    refresh_playing();
    refresh_shelf();
    refresh_clock_and_battery();
    refresh_sources();
}

static void push(ScreenKind screen)
{
    if (app.depth >= STACK_DEPTH) {
        return;
    }
    app.leaving = top();
    app.stack[app.depth++] = screen;
    slide_start(&app.slide, 1, app.now_ms, app.reduce_motion);
}

static void open_now_playing(void)
{
    now_playing_open(&app.now_playing);
    app.around_track = -1;
    push(SCREEN_NOW_PLAYING);
}

static ScreenKind screen_of(HomeSource source)
{
    switch (source) {
    case HOME_PLAYLISTS:
        return SCREEN_PLAYLISTS;
    case HOME_SHELF:
        return SCREEN_SHELF;
    case HOME_PLAYING:
        return SCREEN_NOW_PLAYING;
    case HOME_RADIO:
        return SCREEN_RADIO;
    case HOME_BOOKS:
    case HOME_PODCASTS:
    case HOME_SETTINGS:
    case HOME_SOURCE_COUNT:
        return SCREEN_SOURCE;
    }
    return SCREEN_SOURCE;
}

static int band_index_of(int station)
{
    for (int index = 0; index < app.band_count; index++) {
        if (app.band[index] == station) {
            return index;
        }
    }
    return TUNER_NO_STATION;
}

static int band_target(void)
{
    return app.band_count > 0 ? band_nearest(app.tuner.target, app.band_count).station
                              : TUNER_NO_STATION;
}

static void open_radio(void)
{
    app.tuner.shown = app.tuner.target;
    app.tuner.resting = TUNER_NO_STATION;
    app.tuner.locked = app.radio.active ? band_index_of(app.radio.station) : TUNER_NO_STATION;
    push(SCREEN_RADIO);
}

static void leave_radio(void)
{
    if (app.radio.active) {
        up_next_clear(&app.player.up_next);
    }
    station_player_leave(&app.radio);
}

static void radio_context(int band_index)
{
    StringBuilder context = string_builder_make(app.context, sizeof app.context);
    string_builder_append(&context, "RADIO \xC2\xB7 ");
    for (const char *letter = app.stations.list[app.band[band_index]].name; *letter != '\0';
         letter++) {
        char value = *letter;
        string_builder_append_char(&context,
                                   value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
    }
}

static void tune_in(int band_index)
{
    app.tuner.locked = band_index;
    if (!station_player_tune(&app.radio, &app.player, &app.stations, app.band[band_index],
                             radio_clock_now(app.now_ms))) {
        show_toast("Can't play this station");
        return;
    }
    radio_context(band_index);
    app.around_track = -1;
}

static void radio_ok(void)
{
    if (tuner_snap(&app.tuner, app.now_ms)) {
        return;
    }
    int station = band_target();
    if (station == TUNER_NO_STATION) {
        return;
    }
    if (app.tuner.locked != station || !app.radio.active) {
        tune_in(station);
    }
    if (app.radio.active) {
        if (playback().state == PLAYER_PAUSED) {
            player_toggle_pause(&app.player);
        }
        open_now_playing();
    }
}

static void follow_radio(void)
{
    if (app.display_on && top() == SCREEN_RADIO) {
        if (app.tuner.locked != TUNER_NO_STATION &&
            tuner_target_clarity(&app.tuner) < TUNER_STATIC) {
            app.tuner.locked = TUNER_NO_STATION;
            if (app.radio.active && playback().state == PLAYER_PLAYING) {
                player_toggle_pause(&app.player);
            }
        }
        int ready = tuner_ready(&app.tuner, app.now_ms);
        if (ready != TUNER_NO_STATION) {
            tune_in(ready);
            app.dirty = true;
        }
    }
    station_player_follow(&app.radio, &app.player, &app.stations);
}

static void open_source(HomeSource source)
{
    if (source == HOME_BOOKS || source == HOME_PODCASTS) {
        show_toast("Not built yet");
        return;
    }
    app.opened = source;
    ScreenKind screen = screen_of(source);
    if (screen == SCREEN_SHELF) {
        shelf_open(&app.shelf, library(), &app.colors, app.shelf_position);
    } else if (screen == SCREEN_PLAYLISTS) {
        playlists_open(&app.playlists, library(), &app.colors, 0);
    } else if (screen == SCREEN_RADIO) {
        open_radio();
        return;
    } else if (screen == SCREEN_NOW_PLAYING) {
        if (playback().state == PLAYER_PAUSED) {
            player_toggle_pause(&app.player);
        }
        open_now_playing();
        return;
    }
    push(screen);
}

static void go_home(void)
{
    if (app.depth == 1) {
        show_toast("Already home");
        return;
    }
    app.leaving = top();
    app.depth = 1;
    app.now_playing.seeking = 0;
    home_point_at(&app.home, app.opened, app.now_ms);
    slide_start(&app.slide, -1, app.now_ms, app.reduce_motion);
}

static void open_album(void)
{
    uint16_t album;
    if (shelf_selected_album(&app.shelf, &album)) {
        tracklist_open_album(&app.tracks, library(), album);
        push(SCREEN_TRACKS);
    }
}

static void open_playlist(void)
{
    uint16_t playlist;
    if (playlists_selected(&app.playlists, &playlist)) {
        tracklist_open_playlist(&app.tracks, library(), playlist);
        push(SCREEN_TRACKS);
    }
}

static void play_from_tracks(void)
{
    PlayerListStart start = {.source = app.tracks.query,
                             .position = (uint32_t)app.tracks.list.selected,
                             .seed = app.now_ms,
                             .in_order = true,
                             .shuffled = false};
    leave_radio();
    if (app.tracks.list.count == 0 || !player_play_from(&app.player, start)) {
        show_toast("Can't play this");
        return;
    }
    StringBuilder context = string_builder_make(app.context, sizeof app.context);
    string_builder_append(&context, app.tracks.playlist ? "PLAYLIST \xC2\xB7 " : "ALBUM \xC2\xB7 ");
    for (const char *letter = app.tracks.title; *letter != '\0'; letter++) {
        char value = *letter;
        string_builder_append_char(&context,
                                   value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
    }
    open_now_playing();
}

static void now_playing_ok(void)
{
    if (!now_playing_previewing(&app.now_playing)) {
        player_toggle_pause(&app.player);
        return;
    }
    int slot = app.now_playing.preview + NOW_PLAYING_LOOK_BACK;
    if (player_jump_to_queue(&app.player, app.cursors[slot])) {
        if (playback().state == PLAYER_PAUSED) {
            player_toggle_pause(&app.player);
        }
    }
    now_playing_open(&app.now_playing);
    app.around_track = -1;
}

static void start_seeking(int direction)
{
    app.now_playing.seeking = direction;
    app.now_playing.seek_started_ms = app.now_ms;
    app.seek_applied_ms = app.now_ms;
    app.seek_pending_ms = 0;
}

static void apply_seek(void)
{
    PlayerStatus status = playback();
    int64_t target = (int64_t)status.position_ms + app.seek_pending_ms;
    int64_t last = status.duration_ms > 1000 ? (int64_t)status.duration_ms - 1000 : 0;
    target = target < 0 ? 0 : (target > last ? last : target);
    if (app.seek_pending_ms != 0) {
        player_seek(&app.player, (uint32_t)target);
    }
    app.seek_pending_ms = 0;
    app.seek_applied_ms = app.now_ms;
}

static void stop_seeking(void)
{
    apply_seek();
    app.now_playing.seeking = 0;
}

static void follow_seek(uint32_t elapsed)
{
    if (app.now_playing.seeking == 0) {
        return;
    }
    int32_t rate = (int32_t)now_playing_seek_rate(&app.now_playing, app.now_ms);
    app.seek_pending_ms += app.now_playing.seeking * rate * (int32_t)elapsed;
    if (app.now_ms - app.seek_applied_ms >= SEEK_APPLY_MS) {
        apply_seek();
    }
}

static void change_volume(int direction)
{
    player_change_volume(&app.player, direction);
    app.volume_until_ms = app.now_ms + CHROME_VOLUME_MS;
}

static void set_display(bool on)
{
    app.display_on = on;
    hal_display_set_power(on);
    app.lit = on;
    if (on) {
        app.depth = 1;
        app.now_playing.seeking = 0;
        app.slide.active = false;
        refresh_view();
        home_point_at(&app.home, home_wake_source(has_track()), app.now_ms);
    } else {
        player_save(&app.player);
    }
}

static void power_off(void)
{
    settings_store_capture(&app.settings, playback());
    settings_store_save(&app.settings);
    player_save(&app.player);
    hal_power_off();
}

static void act_in_the_dark(InputAction action)
{
    switch (action.kind) {
    case INPUT_OK:
        player_toggle_pause(&app.player);
        return;
    case INPUT_VOLUME:
        change_volume(action.direction);
        return;
    case INPUT_VOLUME_HOLD:
        player_skip(&app.player, action.direction);
        return;
    case INPUT_POWER:
        set_display(true);
        return;
    case INPUT_POWER_HOLD:
        power_off();
        return;
    case INPUT_TURN:
    case INPUT_HOME:
    case INPUT_VOLUME_REPEAT:
    case INPUT_VOLUME_RELEASE:
        return;
    }
}

static void turn(InputAction action)
{
    switch (top()) {
    case SCREEN_HOME:
        home_turn(&app.home, action.direction, action.time_ms);
        return;
    case SCREEN_SHELF:
        shelf_turn(&app.shelf, action.direction, action.fast, app.now_ms);
        app.shelf_position = app.shelf.list.selected;
        return;
    case SCREEN_PLAYLISTS:
        pointer_list_turn(&app.playlists.list, action.direction);
        return;
    case SCREEN_TRACKS:
        pointer_list_turn(&app.tracks.list, action.direction);
        return;
    case SCREEN_NOW_PLAYING:
        if (!app.radio.active) {
            (void)now_playing_turn(&app.now_playing, action.direction, app.now_ms);
        }
        return;
    case SCREEN_RADIO:
        tuner_turn(&app.tuner, action.direction, app.now_ms);
        return;
    case SCREEN_SOURCE:
        return;
    }
}

static void press_ok(void)
{
    switch (top()) {
    case SCREEN_HOME:
        open_source(app.home.selected);
        return;
    case SCREEN_SHELF:
        open_album();
        return;
    case SCREEN_PLAYLISTS:
        open_playlist();
        return;
    case SCREEN_TRACKS:
        play_from_tracks();
        return;
    case SCREEN_NOW_PLAYING:
        now_playing_ok();
        return;
    case SCREEN_RADIO:
        radio_ok();
        return;
    case SCREEN_SOURCE:
        return;
    }
}

static void act_on_screen(InputAction action)
{
    switch (action.kind) {
    case INPUT_TURN:
        turn(action);
        return;
    case INPUT_OK:
        press_ok();
        return;
    case INPUT_HOME:
        go_home();
        return;
    case INPUT_VOLUME:
        change_volume(action.direction);
        return;
    case INPUT_VOLUME_HOLD:
        if (top() == SCREEN_NOW_PLAYING && has_track()) {
            start_seeking(action.direction);
        } else {
            change_volume(action.direction);
        }
        return;
    case INPUT_VOLUME_REPEAT:
        if (top() != SCREEN_NOW_PLAYING) {
            change_volume(action.direction);
        }
        return;
    case INPUT_POWER:
        set_display(false);
        return;
    case INPUT_POWER_HOLD:
        power_off();
        return;
    case INPUT_VOLUME_RELEASE:
        if (app.now_playing.seeking != 0) {
            stop_seeking();
        }
        return;
    }
}

static void read_input(void)
{
    HalKeyTransition transition;
    while (hal_input_next_transition(&transition)) {
        input_key(&app.input, transition);
    }
    input_update(&app.input, app.now_ms);
    InputAction action;
    while (input_next(&app.input, &action)) {
        app.last_activity_ms = app.now_ms;
        app.dirty = true;
        if (app.display_on) {
            act_on_screen(action);
        } else {
            act_in_the_dark(action);
        }
    }
}

static void draw_placeholder(Canvas *canvas)
{
    char label[32];
    StringBuilder builder = string_builder_make(label, sizeof label);
    for (const char *letter = home_source_name(app.opened); *letter != '\0'; letter++) {
        char value = *letter;
        string_builder_append_char(&builder,
                                   value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
    }
    chrome_placeholder(canvas, app.palette, label, app.view.battery_percent);
}

static NowPlayingLook now_playing_look(void)
{
    PlayerStatus status = playback();
    int64_t position = (int64_t)status.position_ms + app.seek_pending_ms;
    position = position < 0 ? 0 : position;
    position = position > status.duration_ms ? status.duration_ms : position;
    NowPlayingState state = {.playing = status.state == PLAYER_PLAYING,
                             .position_ms = (uint32_t)position,
                             .duration_ms = status.duration_ms,
                             .context = app.context[0] != '\0' ? app.context : "NOW PLAYING",
                             .format = app.format};
    return (NowPlayingLook){.palette = app.palette,
                            .battery_percent = app.view.battery_percent,
                            .now_ms = app.now_ms,
                            .state = state};
}

static void draw_screen(Canvas *canvas, ScreenKind screen)
{
    switch (screen) {
    case SCREEN_HOME:
        home_view_draw(canvas, &app.home, &app.view, app.now_ms);
        return;
    case SCREEN_SHELF:
        shelf_draw(canvas, &app.shelf,
                   (ShelfLook){app.palette, app.shelf_art, app.view.battery_percent, app.now_ms});
        return;
    case SCREEN_PLAYLISTS:
        playlists_draw(canvas, &app.playlists, app.palette, app.view.battery_percent);
        return;
    case SCREEN_TRACKS:
        tracklist_draw(canvas, &app.tracks,
                       (TrackListLook){app.palette, app.tracks_art, app.view.battery_percent,
                                       has_track() ? playback().track : -1});
        return;
    case SCREEN_NOW_PLAYING:
        now_playing_draw(canvas, &app.now_playing, now_playing_look());
        return;
    case SCREEN_RADIO:
        tuner_draw(canvas, &app.tuner,
                   (TunerLook){.palette = app.palette,
                               .battery_percent = app.view.battery_percent,
                               .now_ms = app.now_ms,
                               .band = {&app.stations, app.band, app.band_count},
                               .song = &app.song});
        return;
    case SCREEN_SOURCE:
        draw_placeholder(canvas);
        return;
    }
}

static void draw_shifted(Canvas *canvas, ScreenKind screen, int dx)
{
    Rect whole = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
    Canvas shifted = canvas_shifted(canvas, dx, whole);
    draw_screen(&shifted, screen);
}

static void draw_overlays(Canvas *canvas)
{
    if (app.now_ms < app.volume_until_ms) {
        chrome_volume(canvas, app.palette, playback().volume, HAL_AUDIO_VOLUME_MAX);
    }
    if (app.toast.text != NULL && app.now_ms < app.toast.until_ms) {
        chrome_toast(canvas, app.palette, app.toast.text);
    }
}

static void draw_frame(void *context, Canvas *canvas)
{
    (void)context;
    int offset = slide_offset(&app.slide, SCREEN_WIDTH, app.now_ms);
    if (offset == 0) {
        draw_screen(canvas, top());
    } else {
        int direction = app.slide.direction;
        draw_shifted(canvas, app.leaving, (offset - SCREEN_WIDTH) * direction);
        draw_shifted(canvas, top(), offset * direction);
    }
    draw_overlays(canvas);
}

static void write_strip(void *context, Rect area, const Color *pixels)
{
    (void)context;
    hal_display_write(area.x, area.y, area.width, area.height, pixels);
}

static void render_with(FrameDrawer drawer)
{
    StripRenderer renderer = {
        .strip_pixels = strip_pixels,
        .screen_width = SCREEN_WIDTH,
        .screen_height = SCREEN_HEIGHT,
        .strip_height = STRIP_HEIGHT,
        .background = app.palette->bg,
        .drawer_paints_everything = true,
    };
    strip_renderer_render(&renderer, drawer, (FrameSink){.write = write_strip, .context = NULL});
    if (!app.lit) {
        app.lit = true;
        hal_display_set_power(true);
    }
}

static void render(void)
{
    render_with((FrameDrawer){.draw = draw_frame, .context = NULL});
}

static bool animating(void)
{
    int32_t rest =
        home_index_of(&app.home, app.home.selected) * MOTION_ONE + app.home.nudge * HOME_NUDGE;
    bool lists_moving = app.playlists.list.position != app.playlists.list.selected * MOTION_ONE ||
                        app.tracks.list.position != app.tracks.list.selected * MOTION_ONE;
    return app.slide.active || app.home.position != rest || app.home.nudge != 0 || lists_moving ||
           shelf_animating(&app.shelf, app.now_ms) ||
           now_playing_animating(&app.now_playing, app.now_ms) ||
           (top() == SCREEN_RADIO &&
            (tuner_animating(&app.tuner) || tuner_clarity(&app.tuner) < BAND_ONE)) ||
           app.home.selected != app.home.readout ||
           home_readout_alpha(&app.home, app.now_ms) < 255 ||
           app.now_ms < app.volume_until_ms + 50 || app.now_ms < app.toast.until_ms + 50;
}

static CoverArt full_art(int album)
{
    CoverArt art = {.present = false, .placeholder = album_color(album)};
    if (album < 0) {
        return art;
    }
    if (app.full_album != album) {
        app.full_album = album;
        (void)cover_cache_load_full(&app.covers, (uint16_t)album);
    }
    art.present = cover_cache_full(&app.covers, (uint16_t)album, &art.image) == COVER_LOADED;
    return art;
}

static CoverArt half_art(int position, uint16_t album)
{
    CoverArt art = {.present = false, .placeholder = album_color(album)};
    if (cover_cache_half(&app.covers, position, album, &art.image) != COVER_LOADED) {
        (void)cover_cache_load_half(&app.covers, position, album);
    }
    art.present = cover_cache_half(&app.covers, position, album, &art.image) == COVER_LOADED;
    return art;
}

static bool step_queue(PlayQueueCursor from, int direction, PlayQueueCursor *next)
{
    return play_queue_step(&app.player.queue, from, direction, false, next);
}

static void fill_direction(int direction, int reach)
{
    PlayQueueCursor cursor;
    bool found = play_queue_neighbor(&app.player.queue, direction, false, &cursor);
    for (int step = 1; step <= reach && found; step++) {
        NowPlayingTrack *entry = now_playing_track(&app.now_playing, step * direction);
        uint16_t track;
        entry->valid = play_queue_track_at(&app.player.queue, cursor, &track) &&
                       catalog_track(library(), track, &entry->track);
        if (entry->valid) {
            app.cursors[step * direction + NOW_PLAYING_LOOK_BACK] = cursor;
            entry->art = half_art(step * direction + NOW_PLAYING_LOOK_BACK, entry->track.album);
        }
        found = step_queue(cursor, direction, &cursor);
    }
}

static void fill_around(void)
{
    PlayerStatus status = playback();
    int current = status.has_track ? status.track : -1;
    if (current == app.around_track) {
        return;
    }
    app.around_track = current;
    for (int offset = -NOW_PLAYING_LOOK_BACK; offset <= NOW_PLAYING_LOOK_AHEAD; offset++) {
        now_playing_track(&app.now_playing, offset)->valid = false;
    }
    NowPlayingTrack *now = now_playing_track(&app.now_playing, 0);
    now->valid = current >= 0 && catalog_track(library(), (uint16_t)current, &now->track);
    if (now->valid) {
        now->art = full_art(now->track.album);
        fill_direction(1, NOW_PLAYING_LOOK_AHEAD);
        fill_direction(-1, NOW_PLAYING_LOOK_BACK);
    }
}

static void refresh_song(int band_index)
{
    TunerSong *song = &app.song;
    if (band_index < 0 || band_index >= app.band_count) {
        song->valid = false;
        return;
    }
    if (song->valid && song->station == band_index) {
        song->offset_ms = app.now_ms - app.song_started_ms;
        if (song->offset_ms < song->duration_ms) {
            song->art = half_art(RADIO_SLOT, song->art_album);
            return;
        }
    }
    SchedulePlace place;
    CatalogTrack track;
    song->station = band_index;
    song->valid = station_cursor_at(&app.preview, library(), &app.stations, app.band[band_index],
                                    radio_clock_now(app.now_ms), &place) &&
                  catalog_track(library(), place.song.track, &track);
    if (!song->valid) {
        return;
    }
    StringBuilder title = string_builder_make(song->title, sizeof song->title);
    string_builder_append(&title, track.title);
    StringBuilder artist = string_builder_make(song->artist, sizeof song->artist);
    string_builder_append(&artist, track.artist);
    song->offset_ms = place.offset_ms;
    song->duration_ms = place.song.duration_ms;
    song->art_album = track.album;
    song->art = half_art(RADIO_SLOT, track.album);
    app.song_started_ms = app.now_ms - place.offset_ms;
}

static void prepare_radio_readout(void)
{
    HomeRadio *radio = &app.view.radio;
    int station = band_target();
    radio->band = (TunerBand){&app.stations, app.band, app.band_count};
    radio->position = app.tuner.target;
    radio->on_air = tuner_target_clarity(&app.tuner) == BAND_ONE;
    refresh_song(station);
    catalog_join(radio->song, sizeof radio->song, app.song.valid ? app.song.title : "",
                 app.song.valid ? app.song.artist : "");
}

static void prepare_home(void)
{
    if (app.home.readout == HOME_RADIO) {
        prepare_radio_readout();
    }
    PlayerStatus status = playback();
    CatalogTrack track;
    if (status.has_track && catalog_track(library(), status.track, &track)) {
        app.view.playing.art = half_art(HOME_PLAYING_SLOT, track.album);
    }
    uint16_t album;
    BrowseQuery albums = browse_root_query(BROWSE_ALBUMS);
    if (catalog_index_at(library(), albums, (uint32_t)app.shelf_position, &album)) {
        app.view.shelf.art = half_art(HOME_SHELF_SLOT, album);
    }
}

static void prepare_screen(ScreenKind screen)
{
    uint16_t album;
    switch (screen) {
    case SCREEN_SHELF:
        shelf_prepare(&app.shelf, library(), &app.colors);
        app.shelf_art = full_art(shelf_selected_album(&app.shelf, &album) ? album : NO_ALBUM);
        return;
    case SCREEN_PLAYLISTS:
        playlists_prepare(&app.playlists, library(), &app.colors);
        return;
    case SCREEN_TRACKS:
        tracklist_prepare(&app.tracks, library());
        app.tracks_art = full_art(app.tracks.cover_album);
        return;
    case SCREEN_NOW_PLAYING:
        fill_around();
        return;
    case SCREEN_HOME:
        prepare_home();
        return;
    case SCREEN_RADIO:
        refresh_song(tuner_nearest(&app.tuner));
        return;
    case SCREEN_SOURCE:
        return;
    }
}

static void update_screens(uint32_t fraction)
{
    home_update(&app.home, app.now_ms, fraction);
    shelf_update(&app.shelf, fraction);
    pointer_list_update(&app.playlists.list, fraction);
    pointer_list_update(&app.tracks.list, fraction);
    now_playing_update(&app.now_playing, app.now_ms, fraction);
    tuner_update(&app.tuner, app.now_ms, fraction);
}

static void follow_screen_timeout(void)
{
    uint32_t timeout = settings_screen_timeout_ms(&app.settings.settings);
    if (app.display_on && timeout != 0 && app.now_ms - app.last_activity_ms > timeout) {
        set_display(false);
    }
}

static void draw_scanning(void *context, Canvas *canvas)
{
    (void)context;
    char count[32];
    StringBuilder builder = string_builder_make(count, sizeof count);
    string_builder_append_unsigned(&builder, app.scanned_tracks);
    string_builder_append(&builder, " SONGS");
    chrome_progress(canvas, app.palette, "Scanning your music", count);
}

static void show_scan_progress(uint32_t files, uint32_t tracks)
{
    (void)files;
    app.scanned_tracks = tracks;
    render_with((FrameDrawer){.draw = draw_scanning, .context = NULL});
    hal_system_keep_alive();
}

static void show_cover_progress(uint32_t done, uint32_t total)
{
    (void)done;
    (void)total;
    hal_system_keep_alive();
}

static void draw_reading_colors(void *context, Canvas *canvas)
{
    (void)context;
    char count[32];
    StringBuilder builder = string_builder_make(count, sizeof count);
    string_builder_append_unsigned(&builder, app.colors_done);
    string_builder_append(&builder, " OF ");
    string_builder_append_unsigned(&builder, app.colors_total);
    string_builder_append(&builder, " ALBUMS");
    chrome_progress(canvas, app.palette, "Reading cover colours", count);
}

static void show_color_progress(uint32_t done, uint32_t total)
{
    app.colors_done = done;
    app.colors_total = total;
    render_with((FrameDrawer){.draw = draw_reading_colors, .context = NULL});
    hal_system_keep_alive();
}

static void ensure_colors(void)
{
    if (album_colors_open(&app.colors, library()) ||
        catalog_count(library(), browse_root_query(BROWSE_ALBUMS)) == 0) {
        return;
    }
    AlbumColorsBuild build = {library(), app.color_scratch, show_color_progress};
    if (album_colors_build(build)) {
        (void)album_colors_open(&app.colors, library());
    }
}

static void draw_building_stations(void *context, Canvas *canvas)
{
    (void)context;
    char count[32];
    StringBuilder builder = string_builder_make(count, sizeof count);
    string_builder_append_unsigned(&builder, app.stations_done);
    string_builder_append(&builder, " OF ");
    string_builder_append_unsigned(&builder, app.stations_total);
    string_builder_append(&builder, " SONGS");
    chrome_progress(canvas, app.palette, "Tuning the radio", count);
}

static void show_station_progress(uint32_t done, uint32_t total)
{
    app.stations_done = done;
    app.stations_total = total;
    render_with((FrameDrawer){.draw = draw_building_stations, .context = NULL});
    hal_system_keep_alive();
}

static void ensure_stations(void)
{
    static StationTotals totals;
    if (!station_file_load(library(), &app.stations) &&
        library_count(library(), LIBRARY_TRACKS) > 0) {
        (void)station_file_build(library(), &app.stations, &totals, show_station_progress);
    }
    app.band_count = stations_visible(&app.stations, app.band);
    tuner_open(&app.tuner, app.band_count, 0);
    station_player_init(&app.radio);
    app.preview = (StationCursor){.station = -1};
    app.song.valid = false;
}

static void rescan_library(void)
{
    player_release_output(&app.player);
    album_colors_close(&app.colors);
    cover_cache_close(&app.covers);
    library_store_close(&app.library);
    app.scanned_tracks = 0;
    (void)library_rescan_run((RescanProgress){show_scan_progress, show_cover_progress});
    app.rescan_wanted = false;
    if (!run_start_up()) {
        show_toast("Start-up code missing");
    }
}

ECHO_STARTUP_CODE static void start_engine(void)
{
    (void)card_files_prepare(NULL);
    settings_store_load(&app.settings);
    equalizer_store_load(&app.equalizer);
    library_store_open(&app.library);
    player_init(&app.player, &app.library.library);
    settings_store_restore_playback(&app.settings, &app.player, hal_clock_microseconds());
    player_restore(&app.player);
    settings_store_apply_hardware(&app.settings.settings);
    equalizer_store_apply(&app.equalizer);
    cover_cache_open(&app.covers, &app.library.library);
}

ECHO_STARTUP_CODE static void start_up(void)
{
    uint32_t now_ms = hal_clock_milliseconds();
    app = (FosiosApp){.palette = palette_of(PALETTE_PAPER), .now_ms = now_ms, .dirty = true};
    app.last_frame_ms = now_ms;
    app.last_activity_ms = now_ms;
    app.display_on = true;
    app.depth = 1;
    app.stack[0] = SCREEN_HOME;
    app.full_album = NO_ALBUM;
    app.around_track = -1;
    hal_power_confirm_start(false);
    hal_display_set_rotation(HAL_DISPLAY_PORTRAIT);
    input_init(&app.input);
    start_engine();
    home_init(&app.home, home_sources(has_track(), playlists_count(library()) > 0, false, false),
              home_wake_source(has_track()), now_ms);
    ensure_colors();
    ensure_stations();
    refresh_playlists();
    refresh_strip();
    refresh_view();
}

void app_start(void)
{
    if (!run_start_up()) {
        app = (FosiosApp){.palette = palette_of(PALETTE_PAPER), .display_on = true, .depth = 1};
        hal_display_set_rotation(HAL_DISPLAY_PORTRAIT);
        show_toast("Start-up code missing");
        return;
    }
    if (library_count(&app.library.library, LIBRARY_TRACKS) == 0) {
        rescan_library();
    }
}

void app_step(void)
{
    app.now_ms = hal_clock_milliseconds();
    uint32_t elapsed = app.now_ms - app.last_frame_ms;
    app.last_frame_ms = app.now_ms;
    player_update(&app.player, app.now_ms);
    read_input();
    follow_seek(elapsed);
    update_screens(motion_ease_fraction(elapsed, app.reduce_motion));
    follow_radio();
    if (app.now_ms - app.info_refreshed_ms > INFO_REFRESH_MS) {
        refresh_view();
        app.dirty = true;
    }
    if (app.rescan_wanted) {
        rescan_library();
        app.dirty = true;
    }
    follow_screen_timeout();
    if (app.display_on && (app.dirty || animating())) {
        app.dirty = false;
        prepare_screen(top());
        if (app.slide.active) {
            prepare_screen(app.leaving);
        }
        render();
    }
}

void app_stop(void)
{
    player_save(&app.player);
}

const FrameStats *app_frame_stats(void)
{
    return &app.frame_stats;
}

const char *app_screen_title(void)
{
    return top() == SCREEN_HOME ? "Home" : home_source_name(app.opened);
}

int app_screen_depth(void)
{
    return app.depth;
}

void app_show_notice(const char *title, const char *message)
{
    (void)title;
    show_toast(message);
    app.dirty = true;
}

void app_wake(void)
{
    app.last_activity_ms = hal_clock_milliseconds();
    app.dirty = true;
}

void app_release_audio(void)
{
    player_release_output(&app.player);
}

struct ListenHistory *app_history_to_export(void)
{
    return NULL;
}

void app_remember_dac_volume(uint8_t level)
{
    (void)level;
}

uint32_t app_dac_keys_start(void)
{
    return 0;
}

AppDacKey app_dac_next_key(void)
{
    return APP_DAC_KEY_NONE;
}

void app_dac_keys_stop(void)
{
}

void app_choice_show(const char *title, const StringId *options, int count, int current)
{
    (void)title;
    (void)options;
    (void)count;
    (void)current;
}

int app_choice_step(void)
{
    return -1;
}

void app_choice_close(void)
{
    app.dirty = true;
}

void app_request_rescan(void)
{
    app.rescan_wanted = true;
}

void app_request_rescan_if_music_changed(void)
{
    app.rescan_wanted = true;
}

void app_show_splash(void)
{
}

bool app_charging(void)
{
    return false;
}

bool app_idle(void)
{
    return !app.dirty && !animating();
}
