#include "neodial/setup.h"

#include "core/string_builder.h"
#include "hal/system.h"
#include "neodial/chrome.h"

static const char *const ROW_NAMES[SETUP_ROW_COUNT] = {
    [SETUP_STATIONS] = "Radio stations",
    [SETUP_EQUALIZER] = "Equalizer",
    [SETUP_SLEEP] = "Sleep timer",
    [SETUP_BLUETOOTH] = "Bluetooth",
    [SETUP_BATTERY] = "Battery",
    [SETUP_BATTERY_PERCENT] = "Battery %",
    [SETUP_SCREEN_TIMEOUT] = "Screen timeout",
    [SETUP_AUTO_OFF] = "Auto off",
    [SETUP_USB_MODE] = "USB mode",
    [SETUP_USB_PROMPT] = "Ask when connected",
    [SETUP_BRIGHTNESS] = "Brightness",
    [SETUP_CLOCK] = "Time and date",
    [SETUP_HOUR_FORMAT] = "Clock",
    [SETUP_REDUCE_MOTION] = "Reduce motion",
    [SETUP_PALETTE] = "Palette",
    [SETUP_RESCAN] = "Rescan music",
    [SETUP_ABOUT] = "About",
};

static const uint8_t SLEEP_MINUTES[SETUP_SLEEP_CHOICES] = {0, 15, 30, 60};

static const char *const PRESET_NAMES[] = {"Off",  "Retro",  "Bass",   "Heavy", "Pop",
                                           "Jazz", "Unique", "Custom", "File"};

const char *setup_equalizer_name(const EqualizerStore *equalizer)
{
    EqualizerPreset preset = equalizer->choice.preset;
    if (preset == EQUALIZER_PRESET_FILE && equalizer->choice.preset_name[0] != '\0') {
        return equalizer->choice.preset_name;
    }
    return (size_t)preset < sizeof PRESET_NAMES / sizeof PRESET_NAMES[0] ? PRESET_NAMES[preset]
                                                                         : "";
}

void setup_sleep_text(const SleepTimer *sleep, uint32_t now_ms, char *buffer, uint32_t capacity)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    if (sleep->choice == 0) {
        string_builder_append(&builder, "Off");
        return;
    }
    uint32_t left = (int32_t)(sleep->ends_ms - now_ms) > 0 ? sleep->ends_ms - now_ms : 0;
    string_builder_append_unsigned(&builder, (left + SETUP_MINUTE_MS - 1) / SETUP_MINUTE_MS);
    string_builder_append(&builder, " min left");
}

bool setup_sleep_ended(SleepTimer *sleep, uint32_t now_ms)
{
    if (sleep->choice == 0 || (int32_t)(now_ms - sleep->ends_ms) < 0) {
        return false;
    }
    sleep->choice = 0;
    return true;
}

static void stations_text(const Stations *stations, StringBuilder *builder)
{
    int band[STATIONS_MOST];
    string_builder_append_unsigned(builder, (uint32_t)stations_visible(stations, band));
    string_builder_append(builder, " of ");
    string_builder_append_unsigned(builder, (uint32_t)stations->count);
    string_builder_append(builder, " on");
}

static void timeout_text(uint8_t option, StringBuilder *builder)
{
    uint32_t seconds = settings_timeout_option_seconds(option);
    if (seconds == 0) {
        string_builder_append(builder, "Never");
    } else if (seconds < 60) {
        string_builder_append_unsigned(builder, seconds);
        string_builder_append(builder, " s");
    } else {
        string_builder_append_unsigned(builder, seconds / 60);
        string_builder_append(builder, " min");
    }
}

static void auto_off_text(uint8_t option, StringBuilder *builder)
{
    uint32_t minutes = settings_auto_off_option_minutes(option);
    if (minutes == 0) {
        string_builder_append(builder, "Off");
        return;
    }
    string_builder_append_unsigned(builder, minutes);
    string_builder_append(builder, " min");
}

static bool asks_when_connected(const Setup *setup)
{
    return setup->settings->settings.options[OPTION_USB_PROMPT] == USB_PROMPT_ON;
}

static void value_text(const Setup *setup, int index, StringBuilder *builder)
{
    switch ((SetupRow)index) {
    case SETUP_STATIONS:
        stations_text(setup->stations, builder);
        return;
    case SETUP_EQUALIZER:
        string_builder_append(builder, setup_equalizer_name(setup->equalizer));
        return;
    case SETUP_SLEEP: {
        char sleep[24];
        setup_sleep_text(setup->sleep, setup->now_ms, sleep, sizeof sleep);
        string_builder_append(builder, sleep);
        return;
    }
    case SETUP_BLUETOOTH:
        string_builder_append(builder, setup->bluetooth != NULL ? setup->bluetooth : "");
        return;
    case SETUP_BATTERY:
        if (setup->battery_percent >= 0) {
            string_builder_append_unsigned(builder, (uint32_t)setup->battery_percent);
            string_builder_append_char(builder, '%');
        } else {
            string_builder_append(builder, "\xE2\x80\x94");
        }
        return;
    case SETUP_BATTERY_PERCENT:
        string_builder_append(builder, setup->prefs->hide_battery_percent ? "Off" : "On");
        return;
    case SETUP_CLOCK:
        string_builder_append(builder, setup->clock != NULL ? setup->clock : "");
        return;
    case SETUP_HOUR_FORMAT:
        string_builder_append(builder, setup->prefs->twelve_hour ? "12-hour" : "24-hour");
        return;
    case SETUP_SCREEN_TIMEOUT:
        timeout_text(setup->settings->settings.screen_timeout, builder);
        return;
    case SETUP_AUTO_OFF:
        auto_off_text(setup->settings->settings.auto_off, builder);
        return;
    case SETUP_USB_MODE:
        string_builder_append(
            builder, setup->settings->settings.usb_mode == USB_MODE_DAC ? "DAC" : "Storage");
        return;
    case SETUP_USB_PROMPT:
        string_builder_append(builder, asks_when_connected(setup) ? "On" : "Off");
        return;
    case SETUP_BRIGHTNESS:
        string_builder_append_unsigned(builder, setup->settings->settings.brightness);
        string_builder_append(builder, " of ");
        string_builder_append_unsigned(builder, SETTINGS_BRIGHTNESS_MAX);
        return;
    case SETUP_REDUCE_MOTION:
        string_builder_append(builder, setup->prefs->reduce_motion ? "On" : "Off");
        return;
    case SETUP_PALETTE:
        string_builder_append(builder, setup->prefs->palette == PALETTE_INK     ? "Ink"
                                       : setup->prefs->palette == PALETTE_PAPER ? "Paper"
                                                                                : "Auto");
        return;
    case SETUP_RESCAN:
        return;
    case SETUP_ABOUT:
        string_builder_append(builder, CHROME_PRODUCT_NAME);
        string_builder_append_char(builder, ' ');
        string_builder_append(builder, NEODIAL_VERSION);
        return;
    case SETUP_ROW_COUNT:
        return;
    }
}

bool setup_row(void *context, int index, ListRow *row)
{
    const Setup *setup = context;
    if (index < 0 || index >= SETUP_ROW_COUNT) {
        return false;
    }
    StringBuilder title = string_builder_make(row->title, sizeof row->title);
    string_builder_append(&title, ROW_NAMES[index]);
    StringBuilder value = string_builder_make(row->value, sizeof row->value);
    value_text(setup, index, &value);
    return true;
}

static void next_equalizer(EqualizerStore *equalizer)
{
    EqualizerPreset preset = equalizer->choice.preset;
    equalizer->choice.preset =
        preset >= EQUALIZER_PRESET_UNIQUE ? EQUALIZER_PRESET_OFF : (EqualizerPreset)(preset + 1);
    (void)equalizer_store_apply(equalizer);
    (void)equalizer_store_save(equalizer);
}

static void next_sleep(Setup *setup)
{
    SleepTimer *sleep = setup->sleep;
    sleep->choice = (sleep->choice + 1) % SETUP_SLEEP_CHOICES;
    sleep->ends_ms = setup->now_ms + SLEEP_MINUTES[sleep->choice] * (uint32_t)SETUP_MINUTE_MS;
}

void setup_apply_hardware(const Settings *settings)
{
    settings_store_apply_hardware(settings);
}

static void save_settings(Setup *setup)
{
    setup_apply_hardware(&setup->settings->settings);
    (void)settings_store_save(setup->settings);
}

static void next_timeout(Setup *setup)
{
    Settings *settings = &setup->settings->settings;
    settings->screen_timeout =
        (uint8_t)((settings->screen_timeout + 1) % SCREEN_TIMEOUT_OPTION_COUNT);
    save_settings(setup);
}

static void next_auto_off(Setup *setup)
{
    Settings *settings = &setup->settings->settings;
    settings->auto_off = (uint8_t)((settings->auto_off + 1) % AUTO_OFF_OPTION_COUNT);
    save_settings(setup);
}

static void next_usb_mode(Setup *setup)
{
    Settings *settings = &setup->settings->settings;
    settings->usb_mode = settings->usb_mode == USB_MODE_DAC ? USB_MODE_STORAGE : USB_MODE_DAC;
    save_settings(setup);
}

static void flip_usb_prompt(Setup *setup)
{
    uint8_t *prompt = &setup->settings->settings.options[OPTION_USB_PROMPT];
    *prompt = *prompt == USB_PROMPT_ON ? USB_PROMPT_OFF : USB_PROMPT_ON;
    save_settings(setup);
}

static void next_brightness(Setup *setup)
{
    Settings *settings = &setup->settings->settings;
    settings->brightness = settings->brightness >= SETTINGS_BRIGHTNESS_MAX
                               ? SETTINGS_BRIGHTNESS_MIN
                               : (uint8_t)(settings->brightness + 1);
    save_settings(setup);
}

SetupResult setup_press(Setup *setup, int index)
{
    switch ((SetupRow)index) {
    case SETUP_STATIONS:
        return SETUP_OPEN_STATIONS;
    case SETUP_EQUALIZER:
        next_equalizer(setup->equalizer);
        return SETUP_CHANGED;
    case SETUP_SLEEP:
        next_sleep(setup);
        return SETUP_CHANGED;
    case SETUP_BLUETOOTH:
        return SETUP_OPEN_BLUETOOTH;
    case SETUP_BATTERY:
    case SETUP_ABOUT:
    case SETUP_ROW_COUNT:
        return SETUP_NOTHING;
    case SETUP_SCREEN_TIMEOUT:
        next_timeout(setup);
        return SETUP_CHANGED;
    case SETUP_AUTO_OFF:
        next_auto_off(setup);
        return SETUP_CHANGED;
    case SETUP_USB_MODE:
        next_usb_mode(setup);
        return SETUP_CHANGED;
    case SETUP_USB_PROMPT:
        flip_usb_prompt(setup);
        return SETUP_CHANGED;
    case SETUP_BRIGHTNESS:
        next_brightness(setup);
        return SETUP_CHANGED;
    case SETUP_BATTERY_PERCENT:
        setup->prefs->hide_battery_percent = !setup->prefs->hide_battery_percent;
        (void)prefs_save(setup->prefs);
        return SETUP_CHANGED;
    case SETUP_CLOCK:
        return SETUP_OPEN_CLOCK;
    case SETUP_HOUR_FORMAT:
        setup->prefs->twelve_hour = !setup->prefs->twelve_hour;
        (void)prefs_save(setup->prefs);
        return SETUP_CHANGED;
    case SETUP_REDUCE_MOTION:
        setup->prefs->reduce_motion = !setup->prefs->reduce_motion;
        (void)prefs_save(setup->prefs);
        return SETUP_LOOK_CHANGED;
    case SETUP_PALETTE:
        setup->prefs->palette = (PaletteKind)((setup->prefs->palette + 1) % PALETTE_COUNT);
        (void)prefs_save(setup->prefs);
        return SETUP_LOOK_CHANGED;
    case SETUP_RESCAN:
        return SETUP_RESCAN_NOW;
    }
    return SETUP_NOTHING;
}
