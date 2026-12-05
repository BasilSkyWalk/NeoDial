#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/key_tracker.h"
#include "core/wheel_speed.h"
#include "hal/input.h"

enum {
    INPUT_OK_HOLD_MS = 450,
    INPUT_SKIP_SHOW_MS = 250,
    INPUT_SKIP_HOLD_MS = 700,
    INPUT_POWER_HOLD_MS = 2000,
    INPUT_FAST_CLICKS = 5,
    INPUT_FAST_WINDOW_MS = 350,
    INPUT_PENDING = 4
};

typedef enum InputKind {
    INPUT_TURN,
    INPUT_OK,
    INPUT_HOME,
    INPUT_VOLUME,
    INPUT_SKIP_SHOW,
    INPUT_SKIP,
    INPUT_VOLUME_RELEASE,
    INPUT_POWER,
    INPUT_POWER_HOLD
} InputKind;

typedef struct InputAction {
    InputKind kind;
    int direction;
    bool fast;
    uint32_t time_ms;
} InputAction;

typedef struct SideKey {
    bool down;
    bool shown;
    bool skipped;
    int direction;
    uint32_t down_ms;
} SideKey;

typedef struct Input {
    KeyTracker keys;
    WheelSpeed wheel;
    SideKey side;
    InputAction pending[INPUT_PENDING];
    int pending_count;
} Input;

void input_init(Input *input);
void input_key(Input *input, HalKeyTransition transition);
void input_update(Input *input, uint32_t now_ms);
bool input_next(Input *input, InputAction *action);
