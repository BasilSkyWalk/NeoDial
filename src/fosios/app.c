#include "app/app.h"

#include <stddef.h>

#include "app/startup.h"
#include "core/resident.h"
#include "core/string_builder.h"
#include "engine/card_files.h"
#include "engine/equalizer_store.h"
#include "engine/library_rescan.h"
#include "engine/library_store.h"
#include "engine/player.h"
#include "engine/settings_store.h"
#include "fosios/chrome.h"
#include "fosios/home.h"
#include "fosios/home_view.h"
#include "fosios/input.h"
#include "fosios/motion.h"
#include "fosios/palette.h"
#include "gfx/strip_renderer.h"
#include "hal/audio.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/input.h"
#include "hal/power.h"
#include "hal/system.h"
#include "hal/time.h"

enum {
    SCREEN_WIDTH = HAL_DISPLAY_SHORT_SIDE,
    SCREEN_HEIGHT = HAL_DISPLAY_LONG_SIDE,
    STRIP_HEIGHT = 16,
    INFO_REFRESH_MS = 500
};

typedef enum ScreenKind {
    SCREEN_HOME,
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
    ScreenKind screen;
    ScreenKind leaving;
    HomeSource opened;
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

static void show_toast(const char *text)
{
    app.toast = (Toast){.text = text, .until_ms = app.now_ms + CHROME_TOAST_MS};
}

static void refresh_sources(void)
{
    home_set_sources(&app.home, home_sources(has_track(), false, false, false));
}

static void read_string(uint32_t offset, char *buffer, size_t capacity)
{
    if (!library_read_string(&app.library.library, offset, buffer, capacity)) {
        buffer[0] = '\0';
    }
}

static void read_artist(uint16_t artist, char *buffer, size_t capacity)
{
    LibraryGroup group;
    buffer[0] = '\0';
    if (library_read_group(&app.library.library, LIBRARY_ARTISTS, artist, &group)) {
        read_string(group.name, buffer, capacity);
    }
}

static void join(char *buffer, size_t capacity, const char *left, const char *right)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, left);
    if (left[0] != '\0' && right[0] != '\0') {
        string_builder_append(&builder, " \xC2\xB7 ");
    }
    string_builder_append(&builder, right);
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
    LibraryTrack track;
    LibraryAlbum album;
    if (!status.has_track || !library_read_track(&app.library.library, status.track, &track)) {
        return;
    }
    char artist[HOME_TEXT_BYTES];
    char album_title[HOME_TEXT_BYTES] = "";
    read_string(track.title, playing->title, sizeof playing->title);
    read_artist(track.artist, artist, sizeof artist);
    if (library_read_album(&app.library.library, track.album, &album)) {
        read_string(album.title, album_title, sizeof album_title);
    }
    join(playing->detail, sizeof playing->detail, artist, album_title);
}

static void refresh_shelf(void)
{
    HomeShelf *shelf = &app.view.shelf;
    shelf->albums = library_count(&app.library.library, LIBRARY_ALBUMS);
    LibraryAlbum album;
    if (shelf->albums == 0 || !library_read_album(&app.library.library, shelf->current, &album)) {
        return;
    }
    char artist[HOME_TEXT_BYTES];
    char year[8] = "";
    read_string(album.title, shelf->title, sizeof shelf->title);
    read_artist(album.album_artist, artist, sizeof artist);
    if (album.year != 0) {
        StringBuilder builder = string_builder_make(year, sizeof year);
        string_builder_append_unsigned(&builder, album.year);
    }
    join(shelf->detail, sizeof shelf->detail, artist, year);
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

static void open_source(HomeSource source)
{
    if (source == HOME_BOOKS || source == HOME_PODCASTS) {
        show_toast("Not built yet");
        return;
    }
    if (source == HOME_PLAYING && playback().state == PLAYER_PAUSED) {
        player_toggle_pause(&app.player);
    }
    app.opened = source;
    app.leaving = app.screen;
    app.screen = SCREEN_SOURCE;
    slide_start(&app.slide, 1, app.now_ms, app.reduce_motion);
}

static void go_home(void)
{
    if (app.screen == SCREEN_HOME) {
        show_toast("Already home");
        return;
    }
    app.leaving = app.screen;
    app.screen = SCREEN_HOME;
    home_point_at(&app.home, app.opened, app.now_ms);
    slide_start(&app.slide, -1, app.now_ms, app.reduce_motion);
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
        app.screen = SCREEN_HOME;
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

static void act_on_screen(InputAction action)
{
    switch (action.kind) {
    case INPUT_TURN:
        if (app.screen == SCREEN_HOME) {
            home_turn(&app.home, action.direction, action.time_ms);
        }
        return;
    case INPUT_OK:
        if (app.screen == SCREEN_HOME) {
            open_source(app.home.selected);
        }
        return;
    case INPUT_HOME:
        go_home();
        return;
    case INPUT_VOLUME:
    case INPUT_VOLUME_HOLD:
    case INPUT_VOLUME_REPEAT:
        change_volume(action.direction);
        return;
    case INPUT_POWER:
        set_display(false);
        return;
    case INPUT_POWER_HOLD:
        power_off();
        return;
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
        app.last_activity_ms = app.now_ms;
        app.dirty = true;
        if (app.display_on) {
            act_on_screen(action);
        } else {
            act_in_the_dark(action);
        }
    }
}

static void draw_screen(Canvas *canvas, ScreenKind screen)
{
    if (screen == SCREEN_HOME) {
        home_view_draw(canvas, &app.home, &app.view, app.now_ms);
        return;
    }
    char label[32];
    StringBuilder builder = string_builder_make(label, sizeof label);
    for (const char *letter = home_source_name(app.opened); *letter != '\0'; letter++) {
        char value = *letter;
        string_builder_append_char(&builder,
                                   value >= 'a' && value <= 'z' ? (char)(value - 32) : value);
    }
    chrome_placeholder(canvas, app.palette, label, app.view.battery_percent);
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
        draw_screen(canvas, app.screen);
    } else {
        int direction = app.slide.direction;
        draw_shifted(canvas, app.leaving, (offset - SCREEN_WIDTH) * direction);
        draw_shifted(canvas, app.screen, offset * direction);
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
    return app.slide.active || app.home.position != rest || app.home.nudge != 0 ||
           app.home.selected != app.home.readout ||
           home_readout_alpha(&app.home, app.now_ms) < 255 ||
           app.now_ms < app.volume_until_ms + 50 || app.now_ms < app.toast.until_ms + 50;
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

static void rescan_library(void)
{
    player_release_output(&app.player);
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
}

ECHO_STARTUP_CODE static void start_up(void)
{
    uint32_t now_ms = hal_clock_milliseconds();
    app = (FosiosApp){.palette = palette_of(PALETTE_PAPER), .now_ms = now_ms, .dirty = true};
    app.last_frame_ms = now_ms;
    app.last_activity_ms = now_ms;
    app.display_on = true;
    hal_power_confirm_start(false);
    hal_display_set_rotation(HAL_DISPLAY_PORTRAIT);
    input_init(&app.input);
    start_engine();
    home_init(&app.home, home_sources(has_track(), false, false, false),
              home_wake_source(has_track()), now_ms);
    refresh_view();
}

void app_start(void)
{
    if (!run_start_up()) {
        app = (FosiosApp){.palette = palette_of(PALETTE_PAPER), .display_on = true};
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
    home_update(&app.home, app.now_ms, motion_ease_fraction(elapsed, app.reduce_motion));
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
    return app.screen == SCREEN_HOME ? "Home" : home_source_name(app.opened);
}

int app_screen_depth(void)
{
    return app.screen == SCREEN_HOME ? 1 : 2;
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
