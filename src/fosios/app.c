#include "app/app.h"

#include <stddef.h>

#include "app/startup.h"
#include "core/resident.h"
#include "engine/card_files.h"
#include "fonts/fonts.h"
#include "fosios/palette.h"
#include "gfx/strip_renderer.h"
#include "hal/display.h"
#include "hal/input.h"
#include "hal/power.h"
#include "ui/label.h"

enum {
    SCREEN_WIDTH = HAL_DISPLAY_SHORT_SIDE,
    SCREEN_HEIGHT = HAL_DISPLAY_LONG_SIDE,
    STRIP_HEIGHT = 16,
    STATUS_HEIGHT = 26
};

static const char HOME_TITLE[] = "FosiOS";
static const char FOSIOS_SETTINGS_PATH[] = "/.echo/fosios.bin";

const CardFile INTERFACE_CARD_FILES[] = {
    {FOSIOS_SETTINGS_PATH, CARD_FILE_SMALL_BYTES},
};
const uint32_t INTERFACE_CARD_FILE_COUNT =
    sizeof INTERFACE_CARD_FILES / sizeof INTERFACE_CARD_FILES[0];

typedef struct FosiosApp {
    const Palette *palette;
    bool dirty;
    bool lit;
    FrameStats frame_stats;
} FosiosApp;

static FosiosApp app;
static Color strip_pixels[SCREEN_WIDTH * STRIP_HEIGHT];

ECHO_STARTUP_CODE static void fosios_start(void)
{
    app.dirty = true;
}

ECHO_STARTUP_ENTRY const AppStartup APP_STARTUP = {
    .magic = APP_STARTUP_MAGIC, .start = fosios_start, .read_equalizer = NULL};

const AppStartup *app_startup_borrow(void)
{
    return NULL;
}

void app_startup_return(void)
{
}

static void draw_home(void *context, Canvas *canvas)
{
    (void)context;
    canvas_clear(canvas, app.palette->bg);
    Rect whole = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
    TextStyle title = {.font = &FONT_INTER_SEMIBOLD_16, .color = app.palette->ink};
    label_draw(canvas, title,
               (Label){.area = label_centered_area(title.font, whole, HOME_TITLE),
                       .text = HOME_TITLE});
    canvas_fill_rect(canvas, (Rect){0, STATUS_HEIGHT - 1, SCREEN_WIDTH, 1}, app.palette->faint);
}

static void write_strip(void *context, Rect area, const Color *pixels)
{
    (void)context;
    hal_display_write(area.x, area.y, area.width, area.height, pixels);
}

static void render(void)
{
    StripRenderer renderer = {
        .strip_pixels = strip_pixels,
        .screen_width = SCREEN_WIDTH,
        .screen_height = SCREEN_HEIGHT,
        .strip_height = STRIP_HEIGHT,
        .background = app.palette->bg,
        .drawer_paints_everything = true,
    };
    strip_renderer_render(&renderer, (FrameDrawer){.draw = draw_home, .context = NULL},
                          (FrameSink){.write = write_strip, .context = NULL});
    if (!app.lit) {
        app.lit = true;
        hal_display_set_power(true);
    }
}

static void drain_input(void)
{
    HalKeyTransition transition;
    while (hal_input_next_transition(&transition)) {
    }
}

void app_start(void)
{
    app = (FosiosApp){.palette = palette_of(PALETTE_PAPER), .dirty = true};
    hal_power_confirm_start(false);
    hal_display_set_rotation(HAL_DISPLAY_PORTRAIT);
}

void app_step(void)
{
    drain_input();
    if (app.dirty) {
        app.dirty = false;
        render();
    }
}

void app_stop(void)
{
}

const FrameStats *app_frame_stats(void)
{
    return &app.frame_stats;
}

const char *app_screen_title(void)
{
    return HOME_TITLE;
}

int app_screen_depth(void)
{
    return 1;
}

void app_show_notice(const char *title, const char *message)
{
    (void)title;
    (void)message;
    app.dirty = true;
}

void app_wake(void)
{
    app.dirty = true;
}

void app_release_audio(void)
{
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
}

void app_request_rescan_if_music_changed(void)
{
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
    return !app.dirty;
}
