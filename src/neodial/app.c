#include "app/app.h"

#include <stddef.h>

#include "app/startup.h"
#include "core/i18n.h"
#include "core/resident.h"
#include "core/string_builder.h"
#include "dsp/click.h"
#include "engine/album_colors.h"
#include "engine/card_files.h"
#include "engine/clock_store.h"
#include "engine/cover_cache.h"
#include "engine/equalizer_store.h"
#include "engine/library_rescan.h"
#include "engine/library_store.h"
#include "engine/listen_history.h"
#include "engine/listen_stats.h"
#include "engine/music_check.h"
#include "engine/player.h"
#include "engine/settings_store.h"
#include "engine/spoken_store.h"
#include "gfx/frame_diff.h"
#include "gfx/strip_renderer.h"
#include "hal/audio.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/input.h"
#include "hal/language.h"
#include "hal/power.h"
#include "hal/system.h"
#include "hal/time.h"
#include "neodial/awake.h"
#include "neodial/bt_menu.h"
#include "neodial/catalog.h"
#include "neodial/chrome.h"
#include "neodial/clock_setup.h"
#include "neodial/cover.h"
#include "neodial/dac_keys.h"
#include "neodial/history_facts.h"
#include "neodial/home.h"
#include "neodial/home_view.h"
#include "neodial/input.h"
#include "neodial/library_menu.h"
#include "neodial/motion.h"
#include "neodial/now_playing.h"
#include "neodial/palette.h"
#include "neodial/prefs.h"
#include "neodial/row_list.h"
#include "neodial/setup.h"
#include "neodial/shelf.h"
#include "neodial/song_favorites.h"
#include "neodial/spoken_lists.h"
#include "neodial/station_editor.h"
#include "neodial/station_player.h"
#include "neodial/tracklist.h"
#include "neodial/tuner.h"
#include "neodial/window.h"
#include "radio/band.h"
#include "radio/station_file.h"

enum {
    SCREEN_WIDTH = HAL_DISPLAY_SHORT_SIDE,
    SCREEN_HEIGHT = HAL_DISPLAY_LONG_SIDE,
    EASE_ONE = 1024,
    FULL_TURN_CENTIDEGREES = 36000,
    INTRO_SPIN_MS = 720,
    INTRO_PRESS_MS = 160,
    INTRO_PRESS_PIXELS = 4,
    INTRO_DROP_MS = 340,
    STRIP_HEIGHT = 32,
    SEND_ROWS = 4,
    SCREEN_ON_CLOCK_MHZ = 200,
    IDLE_CLOCK_MHZ = 96,
    INFO_REFRESH_MS = 500,
    STACK_DEPTH = 14,
    LIBRARY_FAST_STEPS = 4,
    LIBRARY_LETTER_MS = 700,
    HOME_PLAYING_SLOT = 8,
    HOME_SHELF_SLOT = 9,
    RADIO_SLOT = 10,
    QUEUE_COUNT_MOST = 99,
    VOLUME_FAST_STEPS = 3,
    WINDOW_STALE = -1000,
    STATIC_WHILE_TUNING = BAND_STATIC_MOST / 3,
    NO_ALBUM = -1
};

typedef enum ScreenKind {
    SCREEN_HOME,
    SCREEN_SHELF,
    SCREEN_LIBRARY_EVEN,
    SCREEN_LIBRARY_ODD,
    SCREEN_TRACKS,
    SCREEN_NOW_PLAYING,
    SCREEN_RADIO,
    SCREEN_SETTINGS,
    SCREEN_STATIONS,
    SCREEN_STATION_ACTIONS,
    SCREEN_ADD_STATION,
    SCREEN_PICK_STATION,
    SCREEN_BOOKS,
    SCREEN_PODCASTS,
    SCREEN_EPISODES,
    SCREEN_BLUETOOTH,
    SCREEN_BLUETOOTH_DEVICE,
    SCREEN_CLOCK,
    SCREEN_SOURCE
} ScreenKind;

typedef struct ToastNote {
    const char *text;
    uint32_t until_ms;
} ToastNote;

typedef struct SideHold {
    bool active;
    int direction;
    uint32_t started_ms;
    const char *text;
} SideHold;

typedef struct UsbChoice {
    RowList list;
    const StringId *options;
    int count;
    int current;
    int result;
    char label[ROW_TEXT_BYTES];
} UsbChoice;

typedef struct NeoDialApp {
    const Palette *palette;
    Input input;
    DacPress dac_pending;
    Home home;
    HomeView view;
    ScreenKind stack[STACK_DEPTH];
    int depth;
    ScreenKind leaving;
    HomeSource opened;
    Shelf shelf;
    int shelf_position;
    LibraryMenu library_menu;
    RowList library_rows[2];
    int library_shown[2];
    char library_letter;
    uint32_t library_letter_until_ms;
    TrackList tracks;
    NowPlaying now_playing;
    PlayQueueCursor window_cursors[NOW_PLAYING_WINDOW];
    int16_t window_up_next[NOW_PLAYING_WINDOW];
    StationAhead ahead[DIAL_STATION_AHEAD];
    int around_track;
    int window_centre;
    int queue_earlier;
    int queue_later;
    bool now_favourite;
    SongFavorites songs;
    char context[CATALOG_TEXT_BYTES + 16];
    char format[24];
    char skip_note[CATALOG_TEXT_BYTES + 16];
    uint32_t volume_turn_until_ms;
    uint8_t volume_before;
    SideHold hold;
    CoverArt shelf_art;
    CoverArt shelf_halves[SHELF_COVERS];
    int shelf_halves_first;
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
    char sleep_text[24];
    Prefs prefs;
    SleepTimer sleep;
    SpokenStore spoken;
    bool books_present;
    bool podcasts_present;
    RowList settings_list;
    RowList clock_list;
    ClockSetup clock_setup;
    char clock_text[ROW_VALUE_BYTES];
    UsbChoice choice;
    StationEditor editor;
    RowList books_list;
    RowList shows_list;
    RowList episodes_list;
    SpokenList books;
    SpokenList shows;
    SpokenList episodes;
    bool summaries_stale;
    bool intro;
    uint32_t intro_started_ms;
    Slide slide;
    ToastNote toast;
    uint32_t volume_until_ms;
    uint32_t now_ms;
    uint32_t last_frame_ms;
    Awake awake;
    BluetoothLink bluetooth;
    BtMenu bt_menu;
    RowList bt_list;
    RowList bt_device_list;
    bool bt_browsing;
    uint32_t bt_drawn_ms;
    char bt_toast[BLUETOOTH_LINK_TOAST_CAPACITY];
    bool dimmed;
    bool usb_power;
    uint32_t info_refreshed_ms;
    bool display_on;
    bool lit;
    bool reduce_motion;
    int look_hour;
    bool dirty;
    bool rescan_wanted;
    bool music_check_wanted;
    uint32_t scanned_tracks;
    SettingsStore settings;
    ClockStore clock;
    ListenHistory history;
    uint32_t static_level;
    EqualizerStore equalizer;
    LibraryStore library;
    Player player;
    FrameStats frame_stats;
} NeoDialApp;

static NeoDialApp app;
static StationTotals station_totals;
static bool stations_stale;
static Color strip_pixels[SCREEN_WIDTH * STRIP_HEIGHT];
static uint32_t row_hashes[SCREEN_HEIGHT];
static FrameDiff frame_diff;

static void start_up(void);
static void show_splash(const char *caption);

ECHO_STARTUP_ENTRY const AppStartup APP_STARTUP = {
    .magic = APP_STARTUP_MAGIC, .start = start_up, .read_equalizer = equalizer_store_read_file};

const AppStartup *app_startup_borrow(void)
{
    window_follow(NULL);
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
    app.toast = (ToastNote){.text = text, .until_ms = app.now_ms + CHROME_TOAST_MS};
}

static void refresh_sources(void)
{
    home_set_sources(&app.home, home_sources(has_track(), app.books_present, app.podcasts_present));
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

static void refresh_library_totals(void)
{
    app.view.library = library_menu_totals(library());
}

static bool chip_time(WallCivil *civil)
{
    HalTime time;
    *civil = (WallCivil){.year = CLOCK_SETUP_UNSET_YEAR, .month = 1, .day = 1};
    if (!hal_time_read(&time) || !time.valid) {
        return false;
    }
    *civil = (WallCivil){time.year, time.month, time.day, time.hour, time.minute, time.second};
    return true;
}

static void refresh_clock_and_battery(void)
{
    WallCivil civil;
    bool set = chip_time(&civil);
    bool twelve_hour = app.prefs.twelve_hour;
    StringBuilder clock = string_builder_make(app.view.clock, sizeof app.view.clock);
    if (set) {
        clock_setup_time_text(&clock, civil.hour, civil.minute, twelve_hour);
    } else {
        string_builder_append(&clock, "--:--");
    }
    clock_setup_summary(set ? &civil : NULL, twelve_hour, app.clock_text, sizeof app.clock_text);
    HalBattery battery = hal_power_battery();
    app.usb_power = battery.usb_power;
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
    app.view.settings.bluetooth = bluetooth_link_summary(&app.bluetooth);
    app.view.settings.equalizer = setup_equalizer_name(&app.equalizer);
    setup_sleep_text(&app.sleep, app.now_ms, app.sleep_text, sizeof app.sleep_text);
    app.view.settings.sleep_timer = app.sleep_text;
    refresh_playing();
    refresh_shelf();
    refresh_clock_and_battery();
    refresh_sources();
    row_list_refresh(&app.settings_list);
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
    case HOME_LIBRARY:
        return SCREEN_LIBRARY_EVEN;
    case HOME_SHELF:
        return SCREEN_SHELF;
    case HOME_PLAYING:
        return SCREEN_NOW_PLAYING;
    case HOME_RADIO:
        return SCREEN_RADIO;
    case HOME_BOOKS:
        return SCREEN_BOOKS;
    case HOME_PODCASTS:
        return SCREEN_PODCASTS;
    case HOME_SETTINGS:
        return SCREEN_SETTINGS;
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
    up_next_clear(&app.player.up_next);
    station_player_leave(&app.radio);
}

static void radio_context(void)
{
    if (!app.radio.active) {
        return;
    }
    StringBuilder context = string_builder_make(app.context, sizeof app.context);
    chrome_append_upper(&context, app.stations.list[app.radio.station].name);
    string_builder_append(&context, app.radio.live ? " \xC2\xB7 LIVE" : " \xC2\xB7 TIME-SHIFTED");
}

static void time_shift(void)
{
    if (app.radio.active && app.radio.live) {
        app.radio.live = false;
        radio_context();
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
    radio_context();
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

static void follow_static(void)
{
    uint32_t level = 0;
    if (app.display_on && top() == SCREEN_RADIO && app.band_count > 0) {
        uint32_t gain = band_static_gain(tuner_clarity(&app.tuner));
        bool waiting = !app.radio.active || app.tuner.locked != band_target();
        if (gain == 0 && waiting) {
            gain = STATIC_WHILE_TUNING;
        }
        level = gain * CLICK_LEVEL_ONE / BAND_ONE;
    }
    if (level != 0 || app.static_level != 0) {
        hal_audio_static(level);
    }
    app.static_level = level;
}

static void pop_screen(void)
{
    if (app.depth <= 1) {
        return;
    }
    app.leaving = top();
    app.depth--;
    slide_start(&app.slide, -1, app.now_ms, app.reduce_motion);
}

static void copy_text(char *buffer, size_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text);
}

static Setup setup_context(void)
{
    return (Setup){.settings = &app.settings,
                   .equalizer = &app.equalizer,
                   .prefs = &app.prefs,
                   .stations = &app.stations,
                   .sleep = &app.sleep,
                   .bluetooth = bluetooth_link_summary(&app.bluetooth),
                   .clock = app.clock_text,
                   .battery_percent = app.view.battery_percent,
                   .now_ms = app.now_ms};
}

static int current_hour(void)
{
    HalTime time;
    return hal_time_read(&time) && time.valid ? time.hour : -1;
}

static void apply_look(void)
{
    app.look_hour = current_hour();
    app.palette = palette_of(palette_for_hour(app.prefs.palette, app.look_hour));
    app.reduce_motion = app.prefs.reduce_motion;
    app.view.palette = app.palette;
}

static void open_stations(void)
{
    station_editor_open(&app.editor);
    push(SCREEN_STATIONS);
}

static bool bluetooth_on_top(void)
{
    return top() == SCREEN_BLUETOOTH || top() == SCREEN_BLUETOOTH_DEVICE;
}

static void fit_bluetooth_list(void)
{
    PointerList *list = &app.bt_list.list;
    list->selected = bt_menu_rebuild(&app.bt_menu, list->selected);
    list->count = app.bt_menu.count;
    row_list_refresh(&app.bt_list);
    row_list_refresh(&app.bt_device_list);
}

static void open_bluetooth(void)
{
    app.bt_menu.pairing = false;
    bt_menu_build(&app.bt_menu, &app.bluetooth, hal_bluetooth_status());
    row_list_open(&app.bt_list, app.bt_menu.count, 1, true);
    bluetooth_link_browse(&app.bluetooth, true, app.now_ms);
    app.bt_browsing = true;
    app.bt_drawn_ms = app.now_ms;
    push(SCREEN_BLUETOOTH);
}

static void step_bluetooth(void)
{
    app.bluetooth.toast_text[0] = '\0';
    bluetooth_link_step(&app.bluetooth, &app.player, app.now_ms);
    if (app.bluetooth.toast_text[0] != '\0') {
        copy_text(app.bt_toast, sizeof app.bt_toast, app.bluetooth.toast_text);
        show_toast(app.bt_toast);
        app.dirty = true;
    }
    if (!bluetooth_on_top()) {
        if (app.bt_browsing) {
            bluetooth_link_browse(&app.bluetooth, false, app.now_ms);
            app.bt_browsing = false;
        }
        return;
    }
    if (app.now_ms - app.bt_drawn_ms >= BT_MENU_REDRAW_MS) {
        app.bt_drawn_ms = app.now_ms;
        fit_bluetooth_list();
        app.dirty = true;
    }
}

static void bluetooth_ok(void)
{
    switch (bt_menu_press(&app.bt_menu, app.bt_list.list.selected, app.now_ms)) {
    case BT_PRESS_BACK:
        pop_screen();
        return;
    case BT_PRESS_OPEN_DEVICE:
        row_list_open(&app.bt_device_list, BT_DEVICE_ROWS, 1, true);
        push(SCREEN_BLUETOOTH_DEVICE);
        return;
    case BT_PRESS_STAY:
        break;
    }
    fit_bluetooth_list();
    app.dirty = true;
}

static void bluetooth_device_ok(void)
{
    if (bt_device_press(&app.bt_menu, app.bt_device_list.list.selected, app.now_ms) ==
        BT_PRESS_BACK) {
        fit_bluetooth_list();
        pop_screen();
    }
}

static void load_clock_setup(void)
{
    WallCivil civil;
    (void)chip_time(&civil);
    clock_setup_load(&app.clock_setup, &civil);
    app.clock_setup.twelve_hour = app.prefs.twelve_hour;
}

static void clock_ok(void)
{
    ClockSetup *setup = &app.clock_setup;
    int selected = app.clock_list.list.selected;
    if (selected == 0) {
        pop_screen();
        return;
    }
    setup->field = selected - 1;
    setup->editing = !setup->editing;
    if (!setup->editing) {
        int value = setup->values[setup->field];
        WallCivil civil;
        (void)chip_time(&civil);
        clock_setup_load(setup, &civil);
        setup->values[setup->field] = value;
        clock_setup_turn(setup, 0);
        clock_setup_store(setup, &civil);
        if (setup->field == CLOCK_MINUTE) {
            civil.second = 0;
        }
        Settings *settings = &app.settings.settings;
        if (!clock_store_set(&app.clock, settings, &civil, settings->options[OPTION_TIME_ZONE],
                             app.now_ms)) {
            show_toast("Can't set the clock");
        }
        refresh_clock_and_battery();
        if (app.clock_list.list.selected < CLOCK_SETUP_ROWS - 1) {
            row_list_turn(&app.clock_list, 1);
        }
    }
    row_list_refresh(&app.clock_list);
}

static void settings_ok(void)
{
    Setup setup = setup_context();
    switch (setup_press(&setup, app.settings_list.list.selected)) {
    case SETUP_OPEN_STATIONS:
        open_stations();
        break;
    case SETUP_OPEN_CLOCK:
        app.clock_setup.editing = false;
        row_list_open(&app.clock_list, CLOCK_SETUP_ROWS, 1, true);
        push(SCREEN_CLOCK);
        break;
    case SETUP_OPEN_BLUETOOTH:
        open_bluetooth();
        break;
    case SETUP_RESCAN_NOW:
        app.rescan_wanted = true;
        break;
    case SETUP_LOOK_CHANGED:
        apply_look();
        break;
    case SETUP_CHANGED:
    case SETUP_NOTHING:
        break;
    }
    refresh_clock_and_battery();
    row_list_refresh(&app.settings_list);
}

static bool editor_screen(ScreenKind screen, EditorPage *page)
{
    static const ScreenKind SCREENS[] = {SCREEN_STATIONS, SCREEN_STATION_ACTIONS,
                                         SCREEN_ADD_STATION, SCREEN_PICK_STATION};
    for (int index = 0; index < (int)(sizeof SCREENS / sizeof SCREENS[0]); index++) {
        if (SCREENS[index] == screen) {
            *page = (EditorPage)index;
            return true;
        }
    }
    return false;
}

static ScreenKind editor_page_screen(EditorPage page)
{
    switch (page) {
    case EDITOR_LIST:
        return SCREEN_STATIONS;
    case EDITOR_ACTIONS:
        return SCREEN_STATION_ACTIONS;
    case EDITOR_KINDS:
        return SCREEN_ADD_STATION;
    case EDITOR_PICK:
        return SCREEN_PICK_STATION;
    }
    return SCREEN_STATIONS;
}

static int station_with_id(uint32_t id)
{
    for (int index = 0; index < app.stations.count; index++) {
        if (app.stations.list[index].id == id) {
            return index;
        }
    }
    return -1;
}

typedef struct BandMarks {
    bool radio;
    uint32_t radio_id;
    uint32_t needle_id;
    int needle_at;
} BandMarks;

static BandMarks band_marks(void)
{
    int target = band_target();
    BandMarks marks = {.radio = app.radio.active, .needle_at = target};
    marks.radio_id = app.radio.active ? app.stations.list[app.radio.station].id : 0;
    marks.needle_id = target != TUNER_NO_STATION ? app.stations.list[app.band[target]].id : 0;
    return marks;
}

static void rebuild_band(BandMarks marks)
{
    if (marks.radio) {
        int station = station_with_id(marks.radio_id);
        if (station < 0) {
            leave_radio();
        } else {
            app.radio.station = station;
            app.radio.cursor.station = station;
        }
    }
    app.preview = (StationCursor){.station = -1};
    app.band_count = stations_visible(&app.stations, app.band);
    int at = band_index_of(station_with_id(marks.needle_id));
    if (at == TUNER_NO_STATION) {
        at = marks.needle_at < 0 ? 0 : marks.needle_at;
        at = at >= app.band_count ? app.band_count - 1 : at;
    }
    tuner_open(&app.tuner, app.band_count, at < 0 ? 0 : at);
    app.tuner.locked = app.radio.active ? band_index_of(app.radio.station) : TUNER_NO_STATION;
    app.song.valid = false;
}

static void pop_to(ScreenKind screen)
{
    app.leaving = top();
    while (app.depth > 1 && top() != screen) {
        app.depth--;
    }
    slide_start(&app.slide, -1, app.now_ms, app.reduce_motion);
}

static void editor_ok(EditorPage page)
{
    BandMarks marks = band_marks();
    EditorOutcome result = station_editor_ok(&app.editor, page);
    if (result.band_changed) {
        rebuild_band(marks);
    }
    if (result.toast != NULL) {
        show_toast(result.toast);
    }
    switch (result.step) {
    case EDITOR_STAY:
        break;
    case EDITOR_BACK:
        pop_screen();
        break;
    case EDITOR_PUSH:
        push(editor_page_screen(result.page));
        break;
    case EDITOR_TO_LIST:
        pop_to(SCREEN_STATIONS);
        break;
    }
    row_list_refresh(station_editor_rows(&app.editor, page));
    row_list_refresh(station_editor_rows(&app.editor, EDITOR_LIST));
}

static void editor_turn(EditorPage page, int direction)
{
    BandMarks marks = band_marks();
    if (station_editor_turn(&app.editor, page, direction)) {
        rebuild_band(marks);
    }
}

static void drop_moving_station(void)
{
    if (app.editor.moving >= 0 && !station_editor_drop(&app.editor)) {
        show_toast("Couldn't save that");
    }
}

static bool spoken_row(void *context, int index, ListRow *row)
{
    return spoken_list_row(context, library(), &app.spoken, index, row);
}

static void play_spoken(const SpokenList *list, const RowList *rows, const char *kind,
                        const char *name)
{
    leave_radio();
    if (!spoken_list_play(list, library(), &app.spoken, &app.player, rows->list.selected)) {
        show_toast("Can't play this");
        return;
    }
    StringBuilder context = string_builder_make(app.context, sizeof app.context);
    string_builder_append(&context, kind);
    string_builder_append(&context, " \xC2\xB7 ");
    string_builder_append(&context, name);
    spoken_upper(app.context);
    app.summaries_stale = true;
    open_now_playing();
}

static const char *selected_title(const RowList *rows)
{
    int slot = rows->list.selected - rows->window_first;
    return slot >= 0 && slot < ROW_LIST_WINDOW && rows->rows[slot].valid ? rows->rows[slot].title
                                                                         : "";
}

static void books_ok(void)
{
    play_spoken(&app.books, &app.books_list, "BOOK", selected_title(&app.books_list));
}

static void shows_ok(void)
{
    BrowseItem item;
    if (!spoken_list_item(&app.shows, library(), app.shows_list.list.selected, &item)) {
        return;
    }
    if (item.kind != BROWSE_ITEM_FOLDER) {
        play_spoken(&app.shows, &app.shows_list, "PODCAST", selected_title(&app.shows_list));
        return;
    }
    if (!spoken_list_open(&app.episodes, library(), &app.shows, app.shows_list.list.selected)) {
        show_toast("No episodes yet");
        return;
    }
    row_list_open(&app.episodes_list, (int)app.episodes.count, 0, false);
    push(SCREEN_EPISODES);
}

static void episodes_ok(void)
{
    play_spoken(&app.episodes, &app.episodes_list, "PODCAST", app.episodes.title);
}

static int library_buffer(ScreenKind screen)
{
    return screen == SCREEN_LIBRARY_ODD ? 1 : 0;
}

static void show_library_level(int level)
{
    int buffer = level % 2;
    const LibraryLevel *shown = &app.library_menu.levels[level];
    row_list_open(&app.library_rows[buffer], shown->count, shown->selected, false);
    app.library_shown[buffer] = level;
}

static const LibraryLevel *library_level_of(ScreenKind screen)
{
    return &app.library_menu.levels[app.library_shown[library_buffer(screen)]];
}

static bool library_row(void *context, int index, ListRow *row)
{
    int playing = has_track() ? (int)playback().track : LIBRARY_MENU_NO_TRACK;
    return library_menu_row(context, library(), index, playing, row);
}

static void play_from_library(LibraryPick pick)
{
    PlayerStatus status = playback();
    if (status.has_track && status.state != PLAYER_IDLE && status.track == pick.track) {
        open_now_playing();
        return;
    }
    PlayerListStart start = {
        .source = pick.source, .position = pick.position, .seed = app.now_ms, .in_order = true};
    leave_radio();
    if (!player_play_from(&app.player, start)) {
        show_toast("Can't play this");
        return;
    }
    library_menu_context(library_menu_top(&app.library_menu), app.context, sizeof app.context);
    open_now_playing();
}

static void library_ok(void)
{
    const RowList *rows = &app.library_rows[library_buffer(top())];
    LibraryPick pick = library_menu_choose(&app.library_menu, library(), rows->list.selected);
    int level = app.library_menu.depth - 1;
    switch (pick.choice) {
    case LIBRARY_CHOICE_OPENED:
        app.library_letter_until_ms = app.now_ms;
        show_library_level(level);
        push(level % 2 == 0 ? SCREEN_LIBRARY_EVEN : SCREEN_LIBRARY_ODD);
        return;
    case LIBRARY_CHOICE_BACK:
        app.library_letter_until_ms = app.now_ms;
        show_library_level(level);
        pop_screen();
        return;
    case LIBRARY_CHOICE_EMPTY:
        show_toast("Nothing here yet");
        return;
    case LIBRARY_CHOICE_PLAY:
        play_from_library(pick);
        return;
    case LIBRARY_CHOICE_NONE:
        return;
    }
}

static void library_turn(InputAction action)
{
    PointerList *list = &app.library_rows[library_buffer(top())].list;
    const LibraryLevel *level = library_level_of(top());
    if (!action.fast) {
        pointer_list_turn(list, action.direction);
        return;
    }
    if (!library_menu_lettered(level)) {
        pointer_list_turn(list, action.direction * LIBRARY_FAST_STEPS);
        return;
    }
    int target = library_menu_jump(level, library(), list->selected, action.direction);
    int moved = target - list->selected;
    pointer_list_turn(list, moved);
    if (moved > 1 || moved < -1) {
        list->position = (target - (moved > 0 ? 1 : -1)) * MOTION_ONE;
    }
    app.library_letter = library_menu_letter(level, library(), target);
    app.library_letter_until_ms = app.now_ms + LIBRARY_LETTER_MS;
}

static void open_source(HomeSource source)
{
    app.opened = source;
    ScreenKind screen = screen_of(source);
    if (screen == SCREEN_SHELF) {
        shelf_open(&app.shelf, library(), &app.colors, app.shelf_position);
    } else if (screen == SCREEN_LIBRARY_EVEN) {
        library_menu_open(&app.library_menu);
        show_library_level(0);
    } else if (screen == SCREEN_RADIO) {
        open_radio();
        return;
    } else if (screen == SCREEN_SETTINGS) {
        row_list_open(&app.settings_list, SETUP_ROW_COUNT, 0, true);
    } else if (screen == SCREEN_BOOKS) {
        if (!spoken_list_shelf(&app.books, library(), SPOKEN_AUDIOBOOK)) {
            show_toast("No books on the card");
            return;
        }
        row_list_open(&app.books_list, (int)app.books.count, 0, false);
    } else if (screen == SCREEN_PODCASTS) {
        if (!spoken_list_shelf(&app.shows, library(), SPOKEN_PODCAST)) {
            show_toast("No podcasts on the card");
            return;
        }
        row_list_open(&app.shows_list, (int)app.shows.count, 0, false);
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
    drop_moving_station();
    app.leaving = top();
    app.depth = 1;
    dial_drop(&app.now_playing.dial);
    app.summaries_stale = true;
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

static void open_shelf_case(void)
{
    uint16_t album;
    if (app.shelf.opening || !shelf_selected_album(&app.shelf, &album)) {
        return;
    }
    if (app.reduce_motion) {
        open_album();
        return;
    }
    shelf_begin_open(&app.shelf, app.now_ms);
}

static void play_from_tracks(void)
{
    if (tracklist_on_back(&app.tracks)) {
        pop_screen();
        return;
    }
    PlayerListStart start = {.source = app.tracks.query,
                             .position = tracklist_track_position(&app.tracks),
                             .seed = app.now_ms,
                             .in_order = true,
                             .shuffled = false};
    leave_radio();
    if (app.tracks.tracks == 0 || !player_play_from(&app.player, start)) {
        show_toast("Can't play this");
        return;
    }
    StringBuilder context = string_builder_make(app.context, sizeof app.context);
    string_builder_append(&context, "ALBUM \xC2\xB7 ");
    chrome_append_upper(&context, app.tracks.title);
    open_now_playing();
}

static bool single_album(void)
{
    return !app.radio.active && app.player.queue.plan.source.kind == BROWSE_ALBUM_TRACKS;
}

static DialContext dial_context(void)
{
    PlayerStatus status = playback();
    return (DialContext){.now_ms = app.now_ms,
                         .station = app.radio.active,
                         .single_album = single_album(),
                         .track = status.has_track ? status.track : -1,
                         .position_ms = status.position_ms,
                         .duration_ms = status.duration_ms,
                         .mode = dial_mode_of(status.shuffle, status.repeat),
                         .earlier = app.queue_earlier,
                         .later = app.queue_later};
}

static void play_if_paused(void)
{
    if (playback().state == PLAYER_PAUSED) {
        player_toggle_pause(&app.player);
    }
}

static void play_ahead(int index)
{
    if (station_player_tune(&app.radio, &app.player, &app.stations, app.radio.station,
                            app.ahead[index].starts)) {
        app.radio.live = false;
        radio_context();
        play_if_paused();
    }
    app.around_track = -1;
}

static int window_slot(int offset)
{
    return offset - app.now_playing.centre + NOW_PLAYING_REACH;
}

static void play_queue_offset(int offset)
{
    int slot = window_slot(offset);
    if (slot < 0 || slot >= NOW_PLAYING_WINDOW || !app.now_playing.window[slot].valid) {
        return;
    }
    if (app.radio.active) {
        play_ahead(offset - 1);
        return;
    }
    int up_next = app.window_up_next[slot];
    bool started = up_next >= 0 ? player_jump_to_up_next(&app.player, (uint16_t)up_next)
                                : player_jump_to_queue(&app.player, app.window_cursors[slot]);
    if (started) {
        play_if_paused();
    }
    app.around_track = -1;
}

static void set_mode(DialMode mode)
{
    static const uint8_t SHUFFLES[DIAL_MODES] = {SHUFFLE_OFF, SHUFFLE_SONGS, SHUFFLE_ALBUMS,
                                                 SHUFFLE_OFF, SHUFFLE_OFF};
    static const uint8_t REPEATS[DIAL_MODES] = {REPEAT_OFF, REPEAT_ALL, REPEAT_ALL, REPEAT_ALL,
                                                REPEAT_ONE};
    PlayerStatus status = playback();
    if (status.shuffle != (ShuffleMode)SHUFFLES[mode]) {
        player_set_shuffle(&app.player, (ShuffleMode)SHUFFLES[mode], app.now_ms);
    }
    if (status.repeat != (RepeatMode)REPEATS[mode]) {
        player_set_repeat(&app.player, (RepeatMode)REPEATS[mode]);
    }
    app.around_track = -1;
}

static void toggle_favourite(void)
{
    PlayerStatus status = playback();
    if (!status.has_track) {
        return;
    }
    FavoriteResult result = song_favorites_toggle(&app.songs, status.track);
    static const char *const NOTES[] = {"Added to favourites", "Removed from favourites",
                                        "Favourites are full"};
    show_toast(result.saved ? NOTES[result.change] : "Can't save favourites");
    app.now_favourite = song_favorites_contains(&app.songs, status.track);
}

static void act_on_dial(DialResult result)
{
    switch (result.effect) {
    case DIAL_NOTHING:
        return;
    case DIAL_PAUSE:
        if (playback().state == PLAYER_PLAYING) {
            time_shift();
        }
        player_toggle_pause(&app.player);
        return;
    case DIAL_SEEK:
        time_shift();
        player_seek(&app.player, result.position_ms);
        return;
    case DIAL_PLAY_NOW:
        play_queue_offset(result.queue_offset);
        app.now_playing.dial.queue_shown = 0;
        return;
    case DIAL_SET_MODE:
        set_mode(result.mode);
        return;
    case DIAL_FAVOURITE:
        toggle_favourite();
        return;
    case DIAL_NOT_ON_STATION:
        show_toast("A station plays in its own order");
        return;
    }
}

static void now_playing_ok(void)
{
    DialContext context = dial_context();
    act_on_dial(dial_ok(&app.now_playing.dial, &context));
}

static void volume_step(int delta)
{
    player_change_volume(&app.player, delta);
    app.volume_turn_until_ms = app.now_ms + DIAL_VOLUME_MS;
    if (!app.display_on) {
        return;
    }
    if (top() == SCREEN_NOW_PLAYING) {
        dial_show_volume(&app.now_playing.dial, playback().volume, app.now_ms);
    } else {
        app.volume_until_ms = app.now_ms + CHROME_VOLUME_MS;
    }
}

static bool can_go_next(PlayerStatus status)
{
    PlayQueueCursor cursor;
    return app.radio.active || app.player.up_next.count > 0 ||
           play_queue_neighbor(&app.player.queue, 1, false, &cursor) || status.repeat == REPEAT_ALL;
}

static bool can_go_back(PlayerStatus status)
{
    PlayQueueCursor cursor;
    return !app.radio.active && status.position_ms <= PLAYER_RESTART_THRESHOLD_MS &&
           (app.player.from_up_next || play_queue_neighbor(&app.player.queue, -1, false, &cursor));
}

static const char *skip_text(int direction)
{
    PlayerStatus status = playback();
    if (!status.has_track) {
        return "Nothing is playing";
    }
    if (direction > 0) {
        return can_go_next(status) ? "Next song \xE2\x80\xBA" : "That's the last song";
    }
    return can_go_back(status) ? "\xE2\x80\xB9 Previous song" : "\xE2\x80\xB9 From the start";
}

static void note_skip(const char *what)
{
    CatalogTrack track;
    PlayerStatus status = playback();
    StringBuilder note = string_builder_make(app.skip_note, sizeof app.skip_note);
    string_builder_append(&note, what);
    if (status.has_track && catalog_track(library(), status.track, &track)) {
        string_builder_append(&note, " \xC2\xB7 ");
        string_builder_append(&note, track.title);
    }
    show_toast(app.skip_note);
}

static void skip_song(int direction)
{
    PlayerStatus status = playback();
    if (!status.has_track || (direction > 0 && !can_go_next(status))) {
        return;
    }
    const char *what = NULL;
    if (direction > 0) {
        player_skip(&app.player, 1);
        what = "Next";
    } else if (can_go_back(status)) {
        player_skip(&app.player, -1);
        what = "Previous";
    } else {
        player_seek(&app.player, 0);
    }
    time_shift();
    dial_drop(&app.now_playing.dial);
    app.around_track = -1;
    if (!app.display_on || top() == SCREEN_NOW_PLAYING) {
        return;
    }
    if (what == NULL) {
        show_toast("From the start");
    } else {
        note_skip(what);
    }
}

static void side_press(int direction)
{
    app.hold.active = false;
    app.volume_before = playback().volume;
    volume_step(direction);
}

static void side_hold_shows(int direction)
{
    player_change_volume(&app.player, (int)app.volume_before - (int)playback().volume);
    app.volume_until_ms = 0;
    app.volume_turn_until_ms = 0;
    dial_hide_volume(&app.now_playing.dial, app.now_ms);
    app.hold = (SideHold){.active = true,
                          .direction = direction,
                          .started_ms = app.now_ms,
                          .text = skip_text(direction)};
}

static bool act_on_side(InputAction action)
{
    switch (action.kind) {
    case INPUT_VOLUME:
        side_press(action.direction);
        return true;
    case INPUT_SKIP_SHOW:
        side_hold_shows(action.direction);
        return true;
    case INPUT_SKIP:
        app.hold.active = false;
        skip_song(action.direction);
        return true;
    case INPUT_VOLUME_RELEASE:
        app.hold.active = false;
        return true;
    case INPUT_TURN:
    case INPUT_OK:
    case INPUT_HOME:
    case INPUT_POWER:
    case INPUT_POWER_HOLD:
        return false;
    }
    return false;
}

static bool turn_is_volume(InputAction action)
{
    if (action.kind != INPUT_TURN || (int32_t)(app.volume_turn_until_ms - app.now_ms) <= 0) {
        return false;
    }
    return !app.display_on || top() != SCREEN_NOW_PLAYING || app.now_playing.dial.grab == DIAL_FREE;
}

static void remember(void)
{
    drop_moving_station();
    app.prefs.needle = app.tuner.target;
    app.prefs.station_id =
        app.radio.active ? app.stations.list[app.radio.station].id : PREFS_NO_STATION;
    (void)prefs_save(&app.prefs);
    spoken_store_flush(&app.spoken, playback(), app.now_ms);
}

static void use_wanted_clock(void)
{
    hal_audio_allow_slow_clock(!app.display_on);
    if (!hal_audio_status().idle) {
        return;
    }
    uint32_t wanted = app.display_on ? SCREEN_ON_CLOCK_MHZ : IDLE_CLOCK_MHZ;
    if (hal_system_clock_mhz() != wanted) {
        hal_system_set_clock_mhz(wanted);
    }
}

static void set_dimmed(bool dimmed)
{
    if (app.dimmed == dimmed) {
        return;
    }
    app.dimmed = dimmed;
    hal_display_set_brightness(dimmed ? SETTINGS_BRIGHTNESS_MIN : app.settings.settings.brightness);
}

static void follow_status(void)
{
    PlayerStatus status = playback();
    ChromePlay play = !status.has_track                ? CHROME_STOPPED
                      : status.state == PLAYER_PLAYING ? CHROME_PLAYING
                                                       : CHROME_PAUSED;
    if (chrome_set_status(!app.prefs.hide_battery_percent, play)) {
        app.dirty = true;
    }
}

static void set_display(bool on)
{
    set_dimmed(false);
    app.display_on = on;
    hal_display_set_power(on);
    app.lit = on;
    use_wanted_clock();
    if (on) {
        frame_diff_forget(&frame_diff);
        app.depth = 1;
        app.slide.active = false;
        app.summaries_stale = true;
        refresh_view();
        home_point_at(&app.home, home_wake_source(has_track()), app.now_ms);
    } else {
        remember();
        player_save(&app.player);
    }
    dial_drop(&app.now_playing.dial);
}

static bool history_on(void)
{
    return app.settings.settings.options[OPTION_LISTEN_HISTORY] == LISTEN_HISTORY_ON;
}

static void follow_history(void)
{
    PlayerStatus status = playback();
    if (history_on()) {
        listen_history_follow(&app.history, library(), &status, app.now_ms);
    } else {
        listen_history_close(&app.history, app.now_ms);
    }
}

static void save_place(void)
{
    remember();
    settings_store_capture(&app.settings, playback());
    settings_store_save(&app.settings);
    player_save(&app.player);
}

static void power_off(void)
{
    show_splash("Turning off");
    listen_history_close(&app.history, app.now_ms);
    save_place();
    hal_display_set_power(false);
    app.lit = false;
    hal_power_off();
}

static void act_in_the_dark(InputAction action)
{
    switch (action.kind) {
    case INPUT_OK:
        player_toggle_pause(&app.player);
        return;
    case INPUT_POWER:
        set_display(true);
        return;
    case INPUT_POWER_HOLD:
        power_off();
        return;
    case INPUT_TURN:
    case INPUT_HOME:
    case INPUT_VOLUME:
    case INPUT_SKIP_SHOW:
    case INPUT_SKIP:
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
    case SCREEN_LIBRARY_EVEN:
    case SCREEN_LIBRARY_ODD:
        library_turn(action);
        return;
    case SCREEN_TRACKS:
        pointer_list_turn(&app.tracks.list, action.direction);
        return;
    case SCREEN_NOW_PLAYING: {
        DialContext context = dial_context();
        dial_turn(&app.now_playing.dial, action.direction, action.fast, &context);
        return;
    }
    case SCREEN_RADIO:
        tuner_turn(&app.tuner, action.direction, app.now_ms);
        return;
    case SCREEN_SETTINGS:
        row_list_turn(&app.settings_list, action.direction);
        return;
    case SCREEN_STATIONS:
        editor_turn(EDITOR_LIST, action.direction);
        return;
    case SCREEN_STATION_ACTIONS:
        editor_turn(EDITOR_ACTIONS, action.direction);
        return;
    case SCREEN_ADD_STATION:
        editor_turn(EDITOR_KINDS, action.direction);
        return;
    case SCREEN_PICK_STATION:
        editor_turn(EDITOR_PICK, action.direction);
        return;
    case SCREEN_BOOKS:
        row_list_turn(&app.books_list, action.direction);
        return;
    case SCREEN_PODCASTS:
        row_list_turn(&app.shows_list, action.direction);
        return;
    case SCREEN_EPISODES:
        row_list_turn(&app.episodes_list, action.direction);
        return;
    case SCREEN_BLUETOOTH:
        row_list_turn(&app.bt_list, action.direction);
        return;
    case SCREEN_BLUETOOTH_DEVICE:
        row_list_turn(&app.bt_device_list, action.direction);
        return;
    case SCREEN_CLOCK:
        if (app.clock_setup.editing) {
            clock_setup_turn(&app.clock_setup, action.direction);
            row_list_refresh(&app.clock_list);
        } else {
            row_list_turn(&app.clock_list, action.direction);
        }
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
        open_shelf_case();
        return;
    case SCREEN_LIBRARY_EVEN:
    case SCREEN_LIBRARY_ODD:
        library_ok();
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
    case SCREEN_SETTINGS:
        settings_ok();
        return;
    case SCREEN_STATIONS:
        editor_ok(EDITOR_LIST);
        return;
    case SCREEN_STATION_ACTIONS:
        editor_ok(EDITOR_ACTIONS);
        return;
    case SCREEN_ADD_STATION:
        editor_ok(EDITOR_KINDS);
        return;
    case SCREEN_PICK_STATION:
        editor_ok(EDITOR_PICK);
        return;
    case SCREEN_BOOKS:
        books_ok();
        return;
    case SCREEN_PODCASTS:
        shows_ok();
        return;
    case SCREEN_EPISODES:
        episodes_ok();
        return;
    case SCREEN_BLUETOOTH:
        bluetooth_ok();
        return;
    case SCREEN_BLUETOOTH_DEVICE:
        bluetooth_device_ok();
        return;
    case SCREEN_CLOCK:
        clock_ok();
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
    case INPUT_POWER:
        set_display(false);
        return;
    case INPUT_POWER_HOLD:
        power_off();
        return;
    case INPUT_VOLUME:
    case INPUT_SKIP_SHOW:
    case INPUT_SKIP:
    case INPUT_VOLUME_RELEASE:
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
        awake_touch(&app.awake, app.now_ms);
        set_dimmed(false);
        app.dirty = true;
        if (turn_is_volume(action)) {
            volume_step(action.direction * (action.fast ? VOLUME_FAST_STEPS : 1));
        } else if (act_on_side(action)) {
            continue;
        } else if (app.display_on) {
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
    chrome_append_upper(&builder, home_source_name(app.opened));
    chrome_placeholder(canvas, app.palette, label, app.view.battery_percent);
}

static NowPlayingLook now_playing_look(void)
{
    PlayerStatus status = playback();
    NowPlayingState state = {.playing = status.state == PLAYER_PLAYING,
                             .station = app.radio.active,
                             .single_album = single_album(),
                             .favourite = app.now_favourite,
                             .mode = dial_mode_of(status.shuffle, status.repeat),
                             .earlier = app.queue_earlier,
                             .later = app.queue_later,
                             .position_ms = status.position_ms,
                             .duration_ms = status.duration_ms,
                             .context = app.context[0] != '\0' ? app.context : "NOW PLAYING",
                             .format = app.format};
    return (NowPlayingLook){.palette = app.palette,
                            .battery_percent = app.view.battery_percent,
                            .now_ms = app.now_ms,
                            .state = state};
}

static void count_label(char *label, size_t capacity, const char *name, uint32_t count,
                        const char *what)
{
    StringBuilder builder = string_builder_make(label, capacity);
    string_builder_append(&builder, name);
    string_builder_append(&builder, " \xC2\xB7 ");
    string_builder_append_unsigned(&builder, count);
    string_builder_append(&builder, what);
}

static void draw_list_screen(Canvas *canvas, ScreenKind screen)
{
    char label[CATALOG_TEXT_BYTES + 16];
    RowListLook look = {.palette = app.palette,
                        .battery_percent = app.view.battery_percent,
                        .label = label,
                        .hint = "OK PLAYS \xC2\xB7 HOLD OK FOR HOME"};
    const RowList *rows = &app.settings_list;
    EditorPage page;
    if (screen == SCREEN_SETTINGS) {
        copy_text(label, sizeof label, "SETTINGS");
        look.hint = "OK CHANGES \xC2\xB7 HOLD OK FOR HOME";
    } else if (editor_screen(screen, &page)) {
        station_editor_label(&app.editor, page, label, sizeof label);
        look.hint = station_editor_hint(&app.editor, page);
        rows = station_editor_rows(&app.editor, page);
    } else if (screen == SCREEN_LIBRARY_EVEN || screen == SCREEN_LIBRARY_ODD) {
        const LibraryLevel *level = library_level_of(screen);
        library_menu_label(level, label, sizeof label);
        look.hint = library_menu_plays(level) ? "OK PLAYS \xC2\xB7 HOLD OK FOR HOME"
                                              : "OK OPENS \xC2\xB7 HOLD OK FOR HOME";
        rows = &app.library_rows[library_buffer(screen)];
        look.letter =
            screen == top() && app.now_ms < app.library_letter_until_ms ? app.library_letter : '\0';
    } else if (screen == SCREEN_BLUETOOTH) {
        copy_text(label, sizeof label, "BLUETOOTH");
        look.hint = bt_menu_hint(&app.bt_menu, app.bt_list.list.selected);
        rows = &app.bt_list;
    } else if (screen == SCREEN_BLUETOOTH_DEVICE) {
        copy_text(label, sizeof label, app.bt_menu.chosen.name);
        spoken_upper(label);
        look.hint = bt_device_hint(&app.bt_menu, app.bt_device_list.list.selected);
        rows = &app.bt_device_list;
    } else if (screen == SCREEN_CLOCK) {
        copy_text(label, sizeof label, "TIME AND DATE");
        look.hint = clock_setup_hint(&app.clock_setup, app.clock_list.list.selected);
        rows = &app.clock_list;
    } else if (screen == SCREEN_BOOKS) {
        count_label(label, sizeof label, "BOOKS", app.books.count, "");
        look.note = "PICKS UP WHERE YOU LEFT OFF";
        rows = &app.books_list;
    } else if (screen == SCREEN_PODCASTS) {
        count_label(label, sizeof label, "PODCASTS", app.shows.count, " SHOWS");
        look.hint = "OK OPENS \xC2\xB7 HOLD OK FOR HOME";
        rows = &app.shows_list;
    } else {
        copy_text(label, sizeof label, app.episodes.title);
        spoken_upper(label);
        rows = &app.episodes_list;
    }
    row_list_draw(canvas, rows, look);
}

static void draw_screen(Canvas *canvas, ScreenKind screen)
{
    switch (screen) {
    case SCREEN_HOME:
        home_view_draw(canvas, &app.home, &app.view, app.now_ms);
        return;
    case SCREEN_SHELF: {
        ShelfLook look = {.palette = app.palette,
                          .cover = app.shelf_art,
                          .halves_first = app.shelf_halves_first,
                          .battery_percent = app.view.battery_percent,
                          .now_ms = app.now_ms};
        for (int slot = 0; slot < SHELF_COVERS; slot++) {
            look.halves[slot] = app.shelf_halves[slot];
        }
        shelf_draw(canvas, &app.shelf, look);
        return;
    }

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
    case SCREEN_LIBRARY_EVEN:
    case SCREEN_LIBRARY_ODD:
    case SCREEN_SETTINGS:
    case SCREEN_STATIONS:
    case SCREEN_STATION_ACTIONS:
    case SCREEN_ADD_STATION:
    case SCREEN_PICK_STATION:
    case SCREEN_BOOKS:
    case SCREEN_PODCASTS:
    case SCREEN_EPISODES:
    case SCREEN_BLUETOOTH:
    case SCREEN_BLUETOOTH_DEVICE:
    case SCREEN_CLOCK:
        draw_list_screen(canvas, screen);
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
    if (app.hold.active) {
        uint32_t held = app.now_ms - app.hold.started_ms;
        int most = INPUT_SKIP_HOLD_MS - INPUT_SKIP_SHOW_MS;
        chrome_hold(canvas, app.palette, app.hold.text, held > (uint32_t)most ? most : (int)held,
                    most);
        return;
    }
    if (top() != SCREEN_NOW_PLAYING && app.now_ms < app.volume_until_ms) {
        chrome_volume(canvas, app.palette, playback().volume, HAL_AUDIO_VOLUME_MAX);
    }
    if (app.toast.text != NULL && app.now_ms < app.toast.until_ms) {
        chrome_toast(canvas, app.palette, app.toast.text);
    }
}

static int ease_out(uint32_t elapsed_ms, uint32_t span_ms)
{
    int64_t left = EASE_ONE - (int64_t)elapsed_ms * EASE_ONE / span_ms;
    return (int)(EASE_ONE - left * left * left / ((int64_t)EASE_ONE * EASE_ONE));
}

static int ease_in_out(uint32_t elapsed_ms, uint32_t span_ms)
{
    int64_t done = (int64_t)elapsed_ms * EASE_ONE / span_ms;
    return (int)(done * done * (3 * EASE_ONE - 2 * done) / ((int64_t)EASE_ONE * EASE_ONE));
}

static void draw_intro(Canvas *canvas, uint32_t elapsed)
{
    int angle = 0;
    int press = 0;
    int drop = 0;
    if (elapsed < INTRO_SPIN_MS) {
        angle = ease_out(elapsed, INTRO_SPIN_MS) * FULL_TURN_CENTIDEGREES / EASE_ONE;
    } else if (elapsed < INTRO_SPIN_MS + INTRO_PRESS_MS) {
        uint32_t pressed = elapsed - INTRO_SPIN_MS;
        uint32_t half = INTRO_PRESS_MS / 2;
        uint32_t depth = pressed < half ? pressed : INTRO_PRESS_MS - pressed;
        press = (int)(depth * INTRO_PRESS_PIXELS / half);
    } else {
        uint32_t falling = elapsed - INTRO_SPIN_MS - INTRO_PRESS_MS;
        drop = ease_in_out(falling, INTRO_DROP_MS) * SCREEN_HEIGHT / EASE_ONE;
    }
    Canvas lowered = *canvas;
    lowered.bounds.y -= drop;
    lowered.clip.y -= drop;
    lowered.clip = rect_intersection(lowered.clip, (Rect){0, 0, SCREEN_WIDTH, SCREEN_HEIGHT});
    if (lowered.clip.width > 0 && lowered.clip.height > 0) {
        chrome_splash(&lowered, app.palette, "", angle, press);
    }
}

static void draw_frame(void *context, Canvas *canvas)
{
    (void)context;
    uint32_t intro_elapsed = app.now_ms - app.intro_started_ms;
    if (app.intro && intro_elapsed < INTRO_SPIN_MS + INTRO_PRESS_MS) {
        draw_intro(canvas, intro_elapsed);
        return;
    }
    int offset = slide_offset(&app.slide, SCREEN_WIDTH, app.now_ms);
    if (offset == 0) {
        draw_screen(canvas, top());
    } else {
        int direction = app.slide.direction;
        draw_shifted(canvas, app.leaving, (offset - SCREEN_WIDTH) * direction);
        draw_shifted(canvas, top(), offset * direction);
    }
    draw_overlays(canvas);
    if (app.intro) {
        draw_intro(canvas, intro_elapsed);
    }
}

static void write_strip(void *context, Rect area, const Color *pixels)
{
    (void)context;
    Rect changed;
    hal_audio_service();
    hal_bluetooth_service();
    if (!frame_diff_changed(&frame_diff, area, pixels, &changed)) {
        return;
    }
    const Color *first_row = pixels + (size_t)(changed.y - area.y) * (size_t)area.width;
    for (int sent = 0; sent < changed.height; sent += SEND_ROWS) {
        int rows = changed.height - sent < SEND_ROWS ? changed.height - sent : SEND_ROWS;
        hal_display_write(changed.x, changed.y + sent, changed.width, rows,
                          first_row + (size_t)sent * (size_t)area.width);
        hal_audio_service();
    }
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
    const PointerList *lists[] = {
        &app.library_rows[0].list, &app.library_rows[1].list, &app.tracks.list,
        &app.settings_list.list,   &app.editor.list.list,     &app.editor.menu.list,
        &app.editor.pick.list,     &app.books_list.list,      &app.shows_list.list,
        &app.episodes_list.list,   &app.bt_list.list,         &app.bt_device_list.list,
        &app.clock_list.list};
    bool lists_moving = false;
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        lists_moving =
            lists_moving || lists[index]->position != lists[index]->selected * MOTION_ONE;
    }
    return app.intro || app.slide.active || app.home.position != rest || lists_moving ||
           shelf_animating(&app.shelf, app.now_ms) ||
           dial_animating(&app.now_playing.dial, app.now_ms) || app.hold.active ||
           (top() == SCREEN_RADIO &&
            (tuner_animating(&app.tuner) || tuner_clarity(&app.tuner) < BAND_ONE)) ||
           app.home.selected != app.home.readout ||
           home_readout_alpha(&app.home, app.now_ms) < 255 ||
           app.now_ms < app.volume_until_ms + 50 || app.now_ms < app.toast.until_ms + 50 ||
           app.now_ms < app.library_letter_until_ms + 50;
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

static int count_direction(int direction)
{
    PlayQueueCursor cursor;
    int count = 0;
    bool found = play_queue_neighbor(&app.player.queue, direction, false, &cursor);
    while (found && count < QUEUE_COUNT_MOST) {
        count++;
        found = step_queue(cursor, direction, &cursor);
    }
    return count;
}

static void count_queue(void)
{
    if (app.radio.active) {
        app.queue_earlier = 0;
        app.queue_later = station_player_ahead(&app.radio, library(), &app.stations, app.ahead,
                                               DIAL_STATION_AHEAD);
        return;
    }
    int later = app.player.up_next.count + count_direction(1);
    app.queue_later = later > QUEUE_COUNT_MOST ? QUEUE_COUNT_MOST : later;
    app.queue_earlier = count_direction(-1) + (app.player.from_up_next ? 1 : 0);
}

static bool queue_entry(int offset, PlayQueueCursor *cursor, int *up_next)
{
    const UpNext *waiting = &app.player.up_next;
    *up_next = -1;
    if (offset > 0 && offset <= waiting->count) {
        *up_next = offset - 1;
        return true;
    }
    int direction = offset > 0 ? 1 : -1;
    int steps = offset > 0 ? offset - waiting->count : -offset;
    PlayQueueCursor at = app.player.queue.cursor;
    if (direction < 0 && app.player.from_up_next) {
        steps--;
    }
    if (steps > 0 && !play_queue_neighbor(&app.player.queue, direction, false, &at)) {
        return false;
    }
    for (int step = 1; step < steps; step++) {
        if (!step_queue(at, direction, &at)) {
            return false;
        }
    }
    *cursor = at;
    return true;
}

static bool track_at_offset(int offset, int slot, uint16_t *track)
{
    PlayerStatus status = playback();
    if (offset == 0) {
        *track = status.track;
        return status.has_track;
    }
    if (offset < -app.queue_earlier || offset > app.queue_later) {
        return false;
    }
    if (app.radio.active) {
        *track = app.ahead[offset - 1].track;
        return true;
    }
    int up_next = -1;
    PlayQueueCursor cursor = {0};
    if (!queue_entry(offset, &cursor, &up_next)) {
        return false;
    }
    app.window_up_next[slot] = (int16_t)up_next;
    app.window_cursors[slot] = cursor;
    if (up_next >= 0) {
        *track = app.player.up_next.tracks[up_next];
        return true;
    }
    return play_queue_track_at(&app.player.queue, cursor, track);
}

static void fill_window(int centre)
{
    NowPlaying *screen = &app.now_playing;
    screen->centre = centre;
    app.window_centre = centre;
    for (int slot = 0; slot < NOW_PLAYING_WINDOW; slot++) {
        int offset = centre + slot - NOW_PLAYING_REACH;
        NowPlayingEntry *entry = &screen->window[slot];
        uint16_t track = 0;
        LibraryTrack record;
        entry->valid =
            track_at_offset(offset, slot, &track) && catalog_track(library(), track, &entry->track);
        if (!entry->valid) {
            continue;
        }
        entry->number = library_read_track(library(), track, &record) ? record.number : 0;
        entry->art = offset == centre
                         ? full_art(entry->track.album)
                         : half_art(((offset % NOW_PLAYING_WINDOW) + NOW_PLAYING_WINDOW) %
                                        NOW_PLAYING_WINDOW,
                                    entry->track.album);
    }
}

static void prepare_now_playing(void)
{
    PlayerStatus status = playback();
    NowPlaying *screen = &app.now_playing;
    int current = status.has_track ? status.track : -1;
    if (current != app.around_track) {
        app.around_track = current;
        screen->now.valid =
            current >= 0 && catalog_track(library(), (uint16_t)current, &screen->now.track);
        app.now_favourite =
            screen->now.valid && song_favorites_contains(&app.songs, (uint16_t)current);
        count_queue();
        app.window_centre = WINDOW_STALE;
    }
    if (!screen->now.valid) {
        return;
    }
    DialGrab grab = screen->dial.grab;
    bool sliding = now_playing_sliding(screen, single_album());
    if ((sliding || grab == DIAL_GRAB_QUEUE) && app.window_centre != screen->dial.queue) {
        fill_window(screen->dial.queue);
    }
    if (!sliding) {
        screen->now.art = full_art(screen->now.track.album);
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
    song->track = place.song.track;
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

static void fill_summary(HomeSpoken *spoken, SpokenKind kind)
{
    SpokenSummary summary = spoken_list_summary(library(), &app.spoken, kind);
    spoken->present = summary.present;
    spoken->count = summary.count;
    spoken->in_progress = summary.in_progress;
    spoken->color = cover_placeholder_color(kind == SPOKEN_PODCAST ? 0x2F5D50u : 0x7A5C3Eu);
    copy_text(spoken->title, sizeof spoken->title, summary.title);
    copy_text(spoken->detail, sizeof spoken->detail, summary.detail);
}

static void prepare_summaries(void)
{
    HomeSource readout = app.home.readout;
    if (!app.summaries_stale || (readout != HOME_BOOKS && readout != HOME_PODCASTS)) {
        return;
    }
    app.summaries_stale = false;
    fill_summary(&app.view.books, SPOKEN_AUDIOBOOK);
    fill_summary(&app.view.podcasts, SPOKEN_PODCAST);
}

static void prepare_home(void)
{
    prepare_summaries();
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

static void prepare_shelf(void)
{
    shelf_prepare(&app.shelf, library(), &app.colors);
    int first = shelf_shown(&app.shelf) - SHELF_REACH;
    app.shelf_halves_first = first;
    for (int slot = 0; slot < SHELF_COVERS; slot++) {
        uint16_t album;
        int position = first + slot;
        app.shelf_halves[slot] = (CoverArt){.present = false};
        if (position >= 0 && shelf_album_at(&app.shelf, position, &album)) {
            app.shelf_halves[slot] = half_art(position, album);
        }
    }
    uint16_t album;
    bool known = shelf_selected_album(&app.shelf, &album);
    if (!shelf_settled(&app.shelf) && !(known && app.full_album == album)) {
        app.shelf_art = (CoverArt){.present = false};
        return;
    }
    app.shelf_art = full_art(known ? album : NO_ALBUM);
}

static void prepare_screen(ScreenKind screen)
{
    switch (screen) {
    case SCREEN_SHELF:
        prepare_shelf();
        return;
    case SCREEN_LIBRARY_EVEN:
    case SCREEN_LIBRARY_ODD: {
        int buffer = library_buffer(screen);
        row_list_prepare(&app.library_rows[buffer], library_row,
                         &app.library_menu.levels[app.library_shown[buffer]]);
        return;
    }
    case SCREEN_TRACKS:
        tracklist_prepare(&app.tracks, library());
        app.tracks_art = full_art(app.tracks.cover_album);
        return;
    case SCREEN_NOW_PLAYING:
        prepare_now_playing();
        return;
    case SCREEN_HOME:
        prepare_home();
        return;
    case SCREEN_RADIO:
        refresh_song(tuner_nearest(&app.tuner));
        return;
    case SCREEN_SETTINGS: {
        Setup setup = setup_context();
        row_list_prepare(&app.settings_list, setup_row, &setup);
        return;
    }
    case SCREEN_STATIONS:
        station_editor_prepare(&app.editor, EDITOR_LIST);
        return;
    case SCREEN_STATION_ACTIONS:
        station_editor_prepare(&app.editor, EDITOR_ACTIONS);
        return;
    case SCREEN_ADD_STATION:
        station_editor_prepare(&app.editor, EDITOR_KINDS);
        return;
    case SCREEN_PICK_STATION:
        station_editor_prepare(&app.editor, EDITOR_PICK);
        return;
    case SCREEN_BOOKS:
        row_list_prepare(&app.books_list, spoken_row, &app.books);
        return;
    case SCREEN_PODCASTS:
        row_list_prepare(&app.shows_list, spoken_row, &app.shows);
        return;
    case SCREEN_EPISODES:
        row_list_prepare(&app.episodes_list, spoken_row, &app.episodes);
        return;
    case SCREEN_BLUETOOTH:
        row_list_prepare(&app.bt_list, bt_menu_row, &app.bt_menu);
        return;
    case SCREEN_BLUETOOTH_DEVICE:
        row_list_prepare(&app.bt_device_list, bt_device_row, &app.bt_menu);
        return;
    case SCREEN_CLOCK:
        if (!app.clock_setup.editing) {
            load_clock_setup();
            row_list_refresh(&app.clock_list);
        }
        row_list_prepare(&app.clock_list, clock_setup_row, &app.clock_setup);
        return;
    case SCREEN_SOURCE:
        return;
    }
}

static void update_screens(uint32_t fraction)
{
    home_update(&app.home, app.now_ms, fraction);
    shelf_update(&app.shelf, fraction);
    if (shelf_opened(&app.shelf, app.now_ms)) {
        if (top() == SCREEN_SHELF) {
            open_album();
        }
        if (top() == SCREEN_SHELF || !app.slide.active) {
            shelf_end_open(&app.shelf);
        }
    }
    pointer_list_update(&app.library_rows[0].list, fraction);
    pointer_list_update(&app.library_rows[1].list, fraction);
    pointer_list_update(&app.tracks.list, fraction);
    DialContext context = dial_context();
    act_on_dial(dial_update(&app.now_playing.dial, &context, fraction));
    tuner_update(&app.tuner, app.now_ms, fraction);
    pointer_list_update(&app.settings_list.list, fraction);
    pointer_list_update(&app.editor.list.list, fraction);
    pointer_list_update(&app.editor.menu.list, fraction);
    pointer_list_update(&app.editor.pick.list, fraction);
    pointer_list_update(&app.books_list.list, fraction);
    pointer_list_update(&app.shows_list.list, fraction);
    pointer_list_update(&app.episodes_list.list, fraction);
    pointer_list_update(&app.bt_list.list, fraction);
    pointer_list_update(&app.bt_device_list.list, fraction);
    pointer_list_update(&app.clock_list.list, fraction);
}

static void follow_awake(void)
{
    if (app.usb_power || playback().state == PLAYER_PLAYING) {
        awake_busy(&app.awake, app.now_ms);
    }
    AwakeTimes times = {.screen_ms = settings_screen_timeout_ms(&app.settings.settings),
                        .power_ms = settings_auto_off_ms(&app.settings.settings)};
    switch (awake_step(&app.awake, times, app.display_on, app.now_ms)) {
    case AWAKE_BRIGHT:
        set_dimmed(false);
        return;
    case AWAKE_DIM:
        set_dimmed(true);
        return;
    case AWAKE_SCREEN_OFF:
        set_display(false);
        return;
    case AWAKE_POWER_OFF:
        power_off();
        return;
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

static uint32_t today(void)
{
    WallCivil civil;
    return clock_store_now(&app.clock, hal_clock_milliseconds(), &civil)
               ? wall_clock_days_from_civil(civil.year, civil.month, civil.day)
               : 0;
}

static void build_stations(void)
{
    static HistoryFacts history;
    uint32_t bytes = 0;
    player_release_output(&app.player);
    void *memory = hal_system_borrow_listing(&bytes);
    StationFactsSource facts = history_facts_open(&history,
                                                  (HistoryFactsPlace){.library = library(),
                                                                      .songs = &app.songs,
                                                                      .zone = app.clock.clock.zone,
                                                                      .today = today()},
                                                  memory, bytes);
    (void)station_file_build(library(), &app.stations, &station_totals, &facts,
                             show_station_progress);
}

static void ensure_stations(void)
{
    bool loaded = !stations_stale && station_file_load(library(), &app.stations);
    stations_stale = false;
    if (!loaded && library_count(library(), LIBRARY_TRACKS) > 0) {
        build_stations();
    }
    station_editor_init(&app.editor, &app.stations, library(), &station_totals,
                        show_station_progress);
    app.band_count = stations_visible(&app.stations, app.band);
    tuner_open(&app.tuner, app.band_count, 0);
    app.tuner.target = band_clamp(app.prefs.needle, app.band_count);
    for (int index = 0; index < app.band_count; index++) {
        if (app.stations.list[app.band[index]].id == app.prefs.station_id) {
            tuner_open(&app.tuner, app.band_count, index);
        }
    }
    app.tuner.shown = app.tuner.target;
    station_player_init(&app.radio);
    app.preview = (StationCursor){.station = -1};
    app.song.valid = false;
}

static void check_music(void)
{
    app.music_check_wanted = false;
    if (hal_system_restart_pending()) {
        return;
    }
    app_show_notice(i18n_text(STR_RESCAN_MUSIC_TITLE), i18n_text(STR_RESCAN_CHECKING));
    if (!music_check_unchanged() || library_count(library(), LIBRARY_TRACKS) == 0) {
        app.rescan_wanted = true;
    } else {
        music_check_note_firmware();
    }
}

static void rescan_library(void)
{
    listen_history_close(&app.history, app.now_ms);
    spoken_store_flush(&app.spoken, playback(), app.now_ms);
    player_release_output(&app.player);
    album_colors_close(&app.colors);
    cover_cache_close(&app.covers);
    library_store_close(&app.library);
    app.scanned_tracks = 0;
    window_follow(NULL);
    RescanOutcome outcome =
        library_rescan_run((RescanProgress){show_scan_progress, show_cover_progress});
    app.rescan_wanted = false;
    if (outcome.result == SCAN_OK) {
        music_check_remember(music_check_fingerprint());
        stations_stale = true;
    }
    if (!run_start_up()) {
        show_toast("Start-up code missing");
    }
}

ECHO_STARTUP_CODE static void attach_english(void)
{
    const uint8_t *pack;
    uint32_t size;
    if (!hal_language_pack(LANGUAGE_ENGLISH, &pack, &size) || !i18n_attach(pack, size)) {
        i18n_detach();
    }
}

ECHO_STARTUP_CODE static void start_engine(void)
{
    attach_english();
    (void)card_files_prepare(NULL);
    settings_store_load(&app.settings);
    clock_store_start(&app.clock, &app.settings.settings, hal_clock_milliseconds());
    app.history.clock = &app.clock.clock;
    app.prefs = prefs_load();
    apply_look();
    show_splash("");
    equalizer_store_load(&app.equalizer);
    library_store_open(&app.library);
    player_init(&app.player, &app.library.library);
    settings_store_restore_playback(&app.settings, &app.player, hal_clock_microseconds());
    player_restore(&app.player);
    up_next_clear(&app.player.up_next);
    setup_apply_hardware(&app.settings.settings);
    equalizer_store_apply(&app.equalizer);
    cover_cache_open(&app.covers, &app.library.library);
    spoken_store_load(&app.spoken, &app.library.library);
    song_favorites_load(&app.songs, &app.library.library);
    player_set_resume(&app.player, spoken_store_resume(&app.spoken));
    bluetooth_link_start(&app.bluetooth, NULL, hal_clock_milliseconds());
}

ECHO_STARTUP_CODE static void start_up(void)
{
    uint32_t now_ms = hal_clock_milliseconds();
    app = (NeoDialApp){.palette = palette_of(PALETTE_PAPER), .now_ms = now_ms, .dirty = true};
    app.last_frame_ms = now_ms;
    awake_init(&app.awake, now_ms);
    frame_diff_init(&frame_diff, row_hashes, SCREEN_HEIGHT);
    app.display_on = true;
    app.depth = 1;
    app.stack[0] = SCREEN_HOME;
    app.full_album = NO_ALBUM;
    app.around_track = -1;
    app.window_centre = WINDOW_STALE;
    dial_init(&app.now_playing.dial);
    hal_power_confirm_start(false);
    hal_display_set_rotation(HAL_DISPLAY_PORTRAIT);
    input_init(&app.input);
    start_engine();
    uint16_t shelf_folder = 0;
    app.books_present = spoken_shelf_folder(library(), SPOKEN_AUDIOBOOK, &shelf_folder);
    app.podcasts_present = spoken_shelf_folder(library(), SPOKEN_PODCAST, &shelf_folder);
    app.summaries_stale = true;
    home_init(&app.home, home_sources(has_track(), app.books_present, app.podcasts_present),
              home_wake_source(has_track()), now_ms);
    ensure_colors();
    ensure_stations();
    refresh_library_totals();
    refresh_view();
}

void app_start(void)
{
    if (!run_start_up()) {
        app = (NeoDialApp){.palette = palette_of(PALETTE_PAPER), .display_on = true, .depth = 1};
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
    hal_audio_service();
    hal_bluetooth_service();
    window_follow(window_load());
    app.now_ms = hal_clock_milliseconds();
    uint32_t elapsed = app.now_ms - app.last_frame_ms;
    app.last_frame_ms = app.now_ms;
    player_update(&app.player, app.now_ms);
    use_wanted_clock();
    clock_store_step(&app.clock, app.now_ms);
    follow_history();
    spoken_store_follow(&app.spoken, playback(), app.now_ms);
    if (setup_sleep_ended(&app.sleep, app.now_ms)) {
        if (playback().state == PLAYER_PLAYING) {
            player_toggle_pause(&app.player);
        }
        show_toast("Sleep timer ended");
        app.dirty = true;
    }
    step_bluetooth();
    read_input();
    if (app.display_on) {
        update_screens(motion_ease_fraction(elapsed, app.reduce_motion));
    }
    follow_radio();
    follow_static();
    if (app.now_ms - app.info_refreshed_ms > INFO_REFRESH_MS) {
        if (app.prefs.palette == PALETTE_AUTO && current_hour() != app.look_hour) {
            apply_look();
        }
        refresh_view();
        app.dirty = true;
    }
    if (app.music_check_wanted) {
        check_music();
    }
    if (app.rescan_wanted) {
        rescan_library();
        app.dirty = true;
    }
    follow_status();
    follow_awake();
    if (app.intro && (!app.display_on || app.now_ms - app.intro_started_ms >=
                                             INTRO_SPIN_MS + INTRO_PRESS_MS + INTRO_DROP_MS)) {
        app.intro = false;
        app.dirty = true;
    }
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
    listen_history_close(&app.history, hal_clock_milliseconds());
    remember();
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

typedef struct Notice {
    const char *title;
    const char *message;
} Notice;

static void draw_splash(void *context, Canvas *canvas)
{
    const Notice *notice = context;
    chrome_splash(canvas, app.palette, notice->message, 0, 0);
}

static void show_splash(const char *caption)
{
    Notice notice = {.title = "", .message = caption};
    frame_diff_forget(&frame_diff);
    render_with((FrameDrawer){.draw = draw_splash, .context = &notice});
}

static void draw_notice(void *context, Canvas *canvas)
{
    const Notice *notice = context;
    const Palette *palette = app.palette != NULL ? app.palette : palette_of(PALETTE_PAPER);
    chrome_notice(canvas, palette, notice->title, notice->message);
}

void app_show_notice(const char *title, const char *message)
{
    Notice notice = {.title = title != NULL ? title : "",
                     .message = message != NULL ? message : ""};
    render_with((FrameDrawer){.draw = draw_notice, .context = &notice});
    app.dirty = true;
}

void app_wake(void)
{
    awake_touch(&app.awake, hal_clock_milliseconds());
    set_dimmed(false);
    app.dirty = true;
    if (!app.display_on) {
        set_display(true);
    }
}

void app_release_audio(void)
{
    if (history_on()) {
        listen_history_note_computer(&app.history, hal_clock_milliseconds());
    }
    app.now_ms = hal_clock_milliseconds();
    save_place();
    player_release_output(&app.player);
    bluetooth_link_sleep(&app.bluetooth);
}

struct ListenHistory *app_history_to_export(void)
{
    return history_on() ? &app.history : NULL;
}

void app_remember_dac_volume(uint8_t level)
{
    app.settings.settings.dac_volume = level;
    (void)settings_store_save(&app.settings);
}

uint32_t app_dac_keys_start(void)
{
    input_init(&app.input);
    app.dac_pending = (DacPress){.key = APP_DAC_KEY_NONE, .count = 0};
    return settings_screen_timeout_ms(&app.settings.settings);
}

static DacPress next_dac_press(uint32_t now_ms)
{
    HalKeyTransition transition;
    while (hal_input_next_transition(&transition)) {
        input_key(&app.input, transition);
    }
    input_update(&app.input, now_ms);
    InputAction action;
    while (input_next(&app.input, &action)) {
        DacPress press = dac_press_of(action);
        if (press.count > 0) {
            return press;
        }
    }
    return (DacPress){.key = APP_DAC_KEY_NONE, .count = 0};
}

AppDacKey app_dac_next_key(void)
{
    if (app.dac_pending.count == 0) {
        app.dac_pending = next_dac_press(hal_clock_milliseconds());
    }
    if (app.dac_pending.count == 0) {
        return APP_DAC_KEY_NONE;
    }
    app.dac_pending.count--;
    return app.dac_pending.key;
}

void app_dac_keys_stop(void)
{
    input_init(&app.input);
    app.dac_pending = (DacPress){.key = APP_DAC_KEY_NONE, .count = 0};
}

static bool choice_row(void *context, int index, ListRow *row)
{
    const UsbChoice *choice = context;
    copy_text(row->title, sizeof row->title, i18n_text(choice->options[index]));
    row->marked = index == choice->current;
    return true;
}

void app_choice_show(const char *title, const StringId *options, int count, int current)
{
    UsbChoice *choice = &app.choice;
    *choice = (UsbChoice){.options = options, .count = count, .current = current, .result = -1};
    copy_text(choice->label, sizeof choice->label, title);
    spoken_upper(choice->label);
    row_list_open(&choice->list, count, current, false);
    input_init(&app.input);
    app.last_frame_ms = hal_clock_milliseconds();
    awake_touch(&app.awake, app.last_frame_ms);
    set_dimmed(false);
    if (!app.display_on) {
        set_display(true);
    }
}

static void draw_choice(void *context, Canvas *canvas)
{
    const UsbChoice *choice = context;
    RowListLook look = {.palette = app.palette,
                        .battery_percent = app.view.battery_percent,
                        .label = choice->label,
                        .hint = "OK CHOOSES"};
    row_list_draw(canvas, &choice->list, look);
}

static void follow_choice(UsbChoice *choice, InputAction action)
{
    if (action.kind == INPUT_TURN) {
        row_list_turn(&choice->list, action.direction);
    } else if (action.kind == INPUT_OK) {
        choice->result = choice->list.list.selected;
    } else if (action.kind == INPUT_HOME) {
        choice->result = choice->current;
    }
}

int app_choice_step(void)
{
    UsbChoice *choice = &app.choice;
    app.now_ms = hal_clock_milliseconds();
    HalKeyTransition transition;
    while (hal_input_next_transition(&transition)) {
        input_key(&app.input, transition);
    }
    input_update(&app.input, app.now_ms);
    InputAction action;
    while (choice->result < 0 && input_next(&app.input, &action)) {
        follow_choice(choice, action);
    }
    pointer_list_update(&choice->list.list,
                        motion_ease_fraction(app.now_ms - app.last_frame_ms, app.reduce_motion));
    app.last_frame_ms = app.now_ms;
    row_list_prepare(&choice->list, choice_row, choice);
    render_with((FrameDrawer){.draw = draw_choice, .context = choice});
    return choice->result;
}

void app_choice_close(void)
{
    input_init(&app.input);
    awake_touch(&app.awake, hal_clock_milliseconds());
    app.dirty = true;
}

void app_request_rescan(void)
{
    app.rescan_wanted = true;
}

void app_request_rescan_if_music_changed(void)
{
    app.music_check_wanted = true;
}

void app_show_splash(void)
{
    if (app.reduce_motion || !app.display_on) {
        return;
    }
    app.intro = true;
    app.intro_started_ms = hal_clock_milliseconds();
    app.dirty = true;
}

bool app_charging(void)
{
    return false;
}

bool app_idle(void)
{
    return !app.dirty && !animating();
}
