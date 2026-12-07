#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/equalizer_store.h"
#include "engine/settings_store.h"
#include "neodial/prefs.h"
#include "neodial/row_list.h"
#include "radio/stations.h"

typedef enum SetupRow {
    SETUP_STATIONS,
    SETUP_EQUALIZER,
    SETUP_SLEEP,
    SETUP_BLUETOOTH,
    SETUP_BATTERY,
    SETUP_BATTERY_PERCENT,
    SETUP_SCREEN_TIMEOUT,
    SETUP_AUTO_OFF,
    SETUP_USB_MODE,
    SETUP_USB_PROMPT,
    SETUP_BRIGHTNESS,
    SETUP_CLOCK,
    SETUP_HOUR_FORMAT,
    SETUP_REDUCE_MOTION,
    SETUP_PALETTE,
    SETUP_RESCAN,
    SETUP_ABOUT,
    SETUP_ROW_COUNT
} SetupRow;

typedef enum SetupResult {
    SETUP_NOTHING,
    SETUP_CHANGED,
    SETUP_OPEN_STATIONS,
    SETUP_OPEN_BLUETOOTH,
    SETUP_OPEN_CLOCK,
    SETUP_RESCAN_NOW,
    SETUP_LOOK_CHANGED
} SetupResult;

enum {
    SETUP_SLEEP_CHOICES = 4,
    SETUP_MINUTE_MS = 60000
};

typedef struct SleepTimer {
    int choice;
    uint32_t ends_ms;
} SleepTimer;

typedef struct Setup {
    SettingsStore *settings;
    EqualizerStore *equalizer;
    Prefs *prefs;
    const Stations *stations;
    SleepTimer *sleep;
    const char *bluetooth;
    const char *clock;
    int battery_percent;
    uint32_t now_ms;
} Setup;

bool setup_row(void *context, int index, ListRow *row);
SetupResult setup_press(Setup *setup, int index);
void setup_sleep_text(const SleepTimer *sleep, uint32_t now_ms, char *buffer, uint32_t capacity);
bool setup_sleep_ended(SleepTimer *sleep, uint32_t now_ms);
const char *setup_equalizer_name(const EqualizerStore *equalizer);
void setup_apply_hardware(const Settings *settings);
