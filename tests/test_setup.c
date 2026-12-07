#include <string.h>

#include "app/startup.h"
#include "check.h"
#include "core/hash.h"
#include "neodial/prefs.h"
#include "neodial/setup.h"

const AppStartup *app_startup_borrow(void)
{
    return NULL;
}

void app_startup_return(void)
{
}

static void preferences_survive_a_round_trip(void)
{
    Prefs prefs = {
        .palette = PALETTE_INK, .reduce_motion = true, .station_id = 0x20003, .needle = -4000};
    uint8_t bytes[PREFS_BYTES];
    prefs_encode(&prefs, bytes);
    Prefs back = prefs_defaults();
    CHECK(prefs_decode(bytes, sizeof bytes, &back));
    CHECK_EQUAL(PALETTE_INK, back.palette);
    CHECK(back.reduce_motion);
    CHECK_EQUAL(0x20003, back.station_id);
    CHECK_EQUAL(-4000, back.needle);
}

static void an_older_file_with_clicks_saved_still_loads(void)
{
    Prefs prefs = {.palette = PALETTE_PAPER, .station_id = 0x10002, .needle = 120};
    uint8_t bytes[PREFS_BYTES];
    prefs_encode(&prefs, bytes);
    bytes[6] = 1;
    uint32_t check = hash_update(HASH_START, bytes, PREFS_BYTES - 4);
    for (int index = 0; index < 4; index++) {
        bytes[PREFS_BYTES - 4 + index] = (uint8_t)(check >> (8 * index));
    }
    Prefs back = prefs_defaults();
    CHECK(prefs_decode(bytes, sizeof bytes, &back));
    CHECK_EQUAL(PALETTE_PAPER, back.palette);
    CHECK_EQUAL(0x10002, back.station_id);
    CHECK_EQUAL(120, back.needle);
}

static void damaged_preferences_are_refused(void)
{
    Prefs prefs = prefs_defaults();
    uint8_t bytes[PREFS_BYTES];
    prefs_encode(&prefs, bytes);
    bytes[6] ^= 1;
    CHECK(!prefs_decode(bytes, sizeof bytes, &prefs));
    CHECK(!prefs_decode(bytes, 8, &prefs));
}

static void the_defaults_have_the_auto_palette_and_no_station(void)
{
    Prefs prefs = prefs_defaults();
    CHECK_EQUAL(PALETTE_AUTO, prefs.palette);
    CHECK_EQUAL(PREFS_NO_STATION, prefs.station_id);
}

static void the_sleep_timer_counts_down_in_minutes(void)
{
    SleepTimer sleep = {.choice = 0};
    char text[24];
    setup_sleep_text(&sleep, 0, text, sizeof text);
    CHECK(strcmp(text, "Off") == 0);
    sleep = (SleepTimer){.choice = 1, .ends_ms = 15 * SETUP_MINUTE_MS};
    setup_sleep_text(&sleep, 0, text, sizeof text);
    CHECK(strcmp(text, "15 min left") == 0);
    setup_sleep_text(&sleep, 14 * SETUP_MINUTE_MS + 1, text, sizeof text);
    CHECK(strcmp(text, "1 min left") == 0);
}

static void the_sleep_timer_ends_once(void)
{
    SleepTimer sleep = {.choice = 2, .ends_ms = 1000};
    CHECK(!setup_sleep_ended(&sleep, 999));
    CHECK(setup_sleep_ended(&sleep, 1000));
    CHECK_EQUAL(0, sleep.choice);
    CHECK(!setup_sleep_ended(&sleep, 5000));
}

static void every_row_has_a_name(void)
{
    Stations stations = {.count = 0};
    Prefs prefs = prefs_defaults();
    SleepTimer sleep = {.choice = 0};
    SettingsStore settings = {.settings = settings_defaults()};
    EqualizerStore equalizer = {.choice = {.preset = EQUALIZER_PRESET_JAZZ}};
    Setup setup = {.settings = &settings,
                   .equalizer = &equalizer,
                   .prefs = &prefs,
                   .stations = &stations,
                   .sleep = &sleep,
                   .battery_percent = 80};
    for (int index = 0; index < SETUP_ROW_COUNT; index++) {
        ListRow row = {.valid = false};
        CHECK(setup_row(&setup, index, &row));
        CHECK(row.title[0] != '\0');
    }
    ListRow equalizer_row = {.valid = false};
    CHECK(setup_row(&setup, SETUP_EQUALIZER, &equalizer_row));
    CHECK(strcmp(equalizer_row.value, "Jazz") == 0);
    ListRow about = {.valid = false};
    CHECK(setup_row(&setup, SETUP_ABOUT, &about));
    CHECK(strcmp(about.value, "NeoDial " NEODIAL_VERSION) == 0);
    ListRow none = {.valid = false};
    CHECK(!setup_row(&setup, SETUP_ROW_COUNT, &none));
}

static void toggles_flip_the_preferences(void)
{
    Stations stations = {.count = 0};
    Prefs prefs = prefs_defaults();
    SleepTimer sleep = {.choice = 0};
    Setup setup = {.prefs = &prefs, .stations = &stations, .sleep = &sleep, .now_ms = 100};
    CHECK_EQUAL(PALETTE_AUTO, prefs.palette);
    CHECK_EQUAL(SETUP_LOOK_CHANGED, setup_press(&setup, SETUP_PALETTE));
    CHECK_EQUAL(PALETTE_PAPER, prefs.palette);
    CHECK_EQUAL(SETUP_LOOK_CHANGED, setup_press(&setup, SETUP_PALETTE));
    CHECK_EQUAL(PALETTE_INK, prefs.palette);
    CHECK_EQUAL(SETUP_LOOK_CHANGED, setup_press(&setup, SETUP_PALETTE));
    CHECK_EQUAL(PALETTE_AUTO, prefs.palette);
    CHECK_EQUAL(SETUP_CHANGED, setup_press(&setup, SETUP_SLEEP));
    CHECK_EQUAL(1, sleep.choice);
    CHECK_EQUAL(100 + 15 * SETUP_MINUTE_MS, sleep.ends_ms);
    CHECK_EQUAL(SETUP_OPEN_STATIONS, setup_press(&setup, SETUP_STATIONS));
    CHECK_EQUAL(SETUP_RESCAN_NOW, setup_press(&setup, SETUP_RESCAN));
}

static void auto_off_steps_through_its_choices(void)
{
    Stations stations = {.count = 0};
    Prefs prefs = prefs_defaults();
    SleepTimer sleep = {.choice = 0};
    SettingsStore settings = {.settings = settings_defaults()};
    EqualizerStore equalizer = {.choice = {.preset = EQUALIZER_PRESET_OFF}};
    Setup setup = {.settings = &settings,
                   .equalizer = &equalizer,
                   .prefs = &prefs,
                   .stations = &stations,
                   .sleep = &sleep};
    const char *const expected[] = {"1 min", "5 min", "10 min", "Off", "1 min"};
    settings.settings.auto_off = 0;
    for (int press = 0; press < 5; press++) {
        CHECK_EQUAL(SETUP_CHANGED, setup_press(&setup, SETUP_AUTO_OFF));
        ListRow row = {.valid = false};
        CHECK(setup_row(&setup, SETUP_AUTO_OFF, &row));
        CHECK(strcmp(row.value, expected[press]) == 0);
    }
}

static void usb_mode_switches_between_storage_and_dac(void)
{
    Stations stations = {.count = 0};
    Prefs prefs = prefs_defaults();
    SleepTimer sleep = {.choice = 0};
    SettingsStore settings = {.settings = settings_defaults()};
    EqualizerStore equalizer = {.choice = {.preset = EQUALIZER_PRESET_OFF}};
    Setup setup = {.settings = &settings,
                   .equalizer = &equalizer,
                   .prefs = &prefs,
                   .stations = &stations,
                   .sleep = &sleep};
    const char *const expected[] = {"Storage", "DAC", "Storage"};
    for (int press = 0; press < 3; press++) {
        ListRow row = {.valid = false};
        CHECK(setup_row(&setup, SETUP_USB_MODE, &row));
        CHECK(strcmp(row.value, expected[press]) == 0);
        CHECK_EQUAL(SETUP_CHANGED, setup_press(&setup, SETUP_USB_MODE));
    }
    CHECK_EQUAL(USB_MODE_DAC, settings.settings.usb_mode);
}

static void asking_when_connected_starts_on_and_turns_off(void)
{
    Stations stations = {.count = 0};
    Prefs prefs = prefs_defaults();
    SleepTimer sleep = {.choice = 0};
    SettingsStore settings = {.settings = settings_defaults()};
    EqualizerStore equalizer = {.choice = {.preset = EQUALIZER_PRESET_OFF}};
    Setup setup = {.settings = &settings,
                   .equalizer = &equalizer,
                   .prefs = &prefs,
                   .stations = &stations,
                   .sleep = &sleep};
    ListRow row = {.valid = false};
    CHECK(setup_row(&setup, SETUP_USB_PROMPT, &row));
    CHECK(strcmp(row.value, "On") == 0);
    CHECK_EQUAL(SETUP_CHANGED, setup_press(&setup, SETUP_USB_PROMPT));
    CHECK_EQUAL(USB_PROMPT_OFF, settings.settings.options[OPTION_USB_PROMPT]);
    CHECK(setup_row(&setup, SETUP_USB_PROMPT, &row));
    CHECK(strcmp(row.value, "Off") == 0);
    CHECK_EQUAL(SETUP_CHANGED, setup_press(&setup, SETUP_USB_PROMPT));
    CHECK_EQUAL(USB_PROMPT_ON, settings.settings.options[OPTION_USB_PROMPT]);
}

int main(void)
{
    static const CheckCase cases[] = {
        preferences_survive_a_round_trip,
        an_older_file_with_clicks_saved_still_loads,
        damaged_preferences_are_refused,
        the_defaults_have_the_auto_palette_and_no_station,
        the_sleep_timer_counts_down_in_minutes,
        the_sleep_timer_ends_once,
        every_row_has_a_name,
        toggles_flip_the_preferences,
        auto_off_steps_through_its_choices,
        usb_mode_switches_between_storage_and_dac,
        asking_when_connected_starts_on_and_turns_off,
    };
    return check_run(cases, (int)(sizeof cases / sizeof cases[0]));
}
