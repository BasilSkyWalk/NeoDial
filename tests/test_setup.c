#include <string.h>

#include "app/startup.h"
#include "check.h"
#include "core/hash.h"
#include "neodial/clock_setup.h"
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
    Prefs prefs = {.palette = PALETTE_INK,
                   .reduce_motion = true,
                   .hide_battery_percent = true,
                   .twelve_hour = true,
                   .station_id = 0x20003,
                   .needle = -4000};
    uint8_t bytes[PREFS_BYTES];
    prefs_encode(&prefs, bytes);
    Prefs back = prefs_defaults();
    CHECK(prefs_decode(bytes, sizeof bytes, &back));
    CHECK_EQUAL(PALETTE_INK, back.palette);
    CHECK(back.reduce_motion);
    CHECK(back.hide_battery_percent);
    CHECK(back.twelve_hour);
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
    CHECK(!back.hide_battery_percent);
    CHECK(!back.twelve_hour);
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
    CHECK_EQUAL(SETUP_OPEN_CLOCK, setup_press(&setup, SETUP_CLOCK));
}

static void the_battery_number_starts_on_and_the_clock_starts_at_24_hours(void)
{
    Stations stations = {.count = 0};
    Prefs prefs = prefs_defaults();
    SleepTimer sleep = {.choice = 0};
    Setup setup = {.prefs = &prefs, .stations = &stations, .sleep = &sleep, .clock = "7 Dec"};
    ListRow row = {.valid = false};
    CHECK(setup_row(&setup, SETUP_BATTERY_PERCENT, &row));
    CHECK(strcmp(row.value, "On") == 0);
    CHECK_EQUAL(SETUP_CHANGED, setup_press(&setup, SETUP_BATTERY_PERCENT));
    CHECK(prefs.hide_battery_percent);
    CHECK(setup_row(&setup, SETUP_BATTERY_PERCENT, &row));
    CHECK(strcmp(row.value, "Off") == 0);
    CHECK(setup_row(&setup, SETUP_HOUR_FORMAT, &row));
    CHECK(strcmp(row.value, "24-hour") == 0);
    CHECK_EQUAL(SETUP_CHANGED, setup_press(&setup, SETUP_HOUR_FORMAT));
    CHECK(prefs.twelve_hour);
    CHECK(setup_row(&setup, SETUP_HOUR_FORMAT, &row));
    CHECK(strcmp(row.value, "12-hour") == 0);
    CHECK(setup_row(&setup, SETUP_CLOCK, &row));
    CHECK(strcmp(row.value, "7 Dec") == 0);
}

static ClockSetup clock_at(int year, int month, int day, int hour, int minute)
{
    WallCivil civil = {.year = (uint16_t)year,
                       .month = (uint8_t)month,
                       .day = (uint8_t)day,
                       .hour = (uint8_t)hour,
                       .minute = (uint8_t)minute};
    ClockSetup setup = {.editing = false};
    clock_setup_load(&setup, &civil);
    return setup;
}

static void turning_a_clock_field_wraps_at_its_ends(void)
{
    ClockSetup setup = clock_at(2026, 12, 7, 23, 59);
    setup.field = CLOCK_HOUR;
    clock_setup_turn(&setup, 1);
    CHECK_EQUAL(0, setup.values[CLOCK_HOUR]);
    clock_setup_turn(&setup, -1);
    CHECK_EQUAL(23, setup.values[CLOCK_HOUR]);
    setup.field = CLOCK_MINUTE;
    clock_setup_turn(&setup, 1);
    CHECK_EQUAL(0, setup.values[CLOCK_MINUTE]);
    setup.field = CLOCK_MONTH;
    clock_setup_turn(&setup, 1);
    CHECK_EQUAL(1, setup.values[CLOCK_MONTH]);
    setup.field = CLOCK_YEAR;
    clock_setup_turn(&setup, -1);
    CHECK_EQUAL(2025, setup.values[CLOCK_YEAR]);
    clock_setup_turn(&setup, -1);
    clock_setup_turn(&setup, -1);
    CHECK_EQUAL(WALL_CLOCK_LAST_YEAR, setup.values[CLOCK_YEAR]);
}

static void the_day_follows_the_length_of_the_month(void)
{
    ClockSetup setup = clock_at(2028, 1, 31, 10, 0);
    setup.field = CLOCK_MONTH;
    clock_setup_turn(&setup, 1);
    CHECK_EQUAL(2, setup.values[CLOCK_MONTH]);
    CHECK_EQUAL(29, setup.values[CLOCK_DAY]);
    setup.field = CLOCK_YEAR;
    clock_setup_turn(&setup, 1);
    CHECK_EQUAL(28, setup.values[CLOCK_DAY]);
    setup.field = CLOCK_DAY;
    clock_setup_turn(&setup, 1);
    CHECK_EQUAL(1, setup.values[CLOCK_DAY]);
    clock_setup_turn(&setup, -1);
    CHECK_EQUAL(28, setup.values[CLOCK_DAY]);
    WallCivil civil = {.second = 30};
    clock_setup_store(&setup, &civil);
    CHECK_EQUAL(2029, civil.year);
    CHECK_EQUAL(2, civil.month);
    CHECK_EQUAL(28, civil.day);
    CHECK_EQUAL(10, civil.hour);
    CHECK_EQUAL(30, civil.second);
}

static void the_time_reads_in_either_clock(void)
{
    char text[24];
    WallCivil afternoon = {.year = 2026, .month = 12, .day = 7, .hour = 14, .minute = 7};
    clock_setup_summary(&afternoon, false, text, sizeof text);
    CHECK(strcmp(text, "7 Dec \xC2\xB7 14:07") == 0);
    clock_setup_summary(&afternoon, true, text, sizeof text);
    CHECK(strcmp(text, "7 Dec \xC2\xB7 2:07 PM") == 0);
    WallCivil midnight = {.year = 2026, .month = 1, .day = 1, .hour = 0, .minute = 5};
    clock_setup_summary(&midnight, true, text, sizeof text);
    CHECK(strcmp(text, "1 Jan \xC2\xB7 12:05 AM") == 0);
    clock_setup_summary(NULL, true, text, sizeof text);
    CHECK(strcmp(text, "Not set") == 0);
}

static void the_field_being_set_shows_between_arrows(void)
{
    ClockSetup setup = clock_at(2026, 12, 7, 14, 7);
    ListRow row = {.valid = false};
    CHECK(clock_setup_row(&setup, 0, &row));
    CHECK(row.value[0] == '\0');
    CHECK(clock_setup_row(&setup, 1 + CLOCK_HOUR, &row));
    CHECK(strcmp(row.title, "Hour") == 0);
    CHECK(strcmp(row.value, "14") == 0);
    setup.twelve_hour = true;
    setup.editing = true;
    setup.field = CLOCK_HOUR;
    CHECK(clock_setup_row(&setup, 1 + CLOCK_HOUR, &row));
    CHECK(strcmp(row.value, "< 2 PM >") == 0);
    CHECK(clock_setup_row(&setup, 1 + CLOCK_MONTH, &row));
    CHECK(strcmp(row.value, "Dec") == 0);
    CHECK(!clock_setup_row(&setup, CLOCK_SETUP_ROWS, &row));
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
        the_battery_number_starts_on_and_the_clock_starts_at_24_hours,
        turning_a_clock_field_wraps_at_its_ends,
        the_day_follows_the_length_of_the_month,
        the_time_reads_in_either_clock,
        the_field_being_set_shows_between_arrows,
        auto_off_steps_through_its_choices,
        usb_mode_switches_between_storage_and_dac,
        asking_when_connected_starts_on_and_turns_off,
    };
    return check_run(cases, (int)(sizeof cases / sizeof cases[0]));
}
