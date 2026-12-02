#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/key_tracker.h"
#include "core/wheel_speed.h"
#include "hal/input.h"

enum {
    INPUT_OK_HOLD_MS = 450,
    INPUT_VOLUME_HOLD_MS = 400,
    INPUT_VOLUME_REPEAT_MS = 120,
    INPUT_POWER_HOLD_MS = 2000,
    INPUT_FAST_CLICKS = 5,
    INPUT_FAST_WINDOW_MS = 350
};

typedef enum InputKind {
    INPUT_TURN,
    INPUT_OK,
    INPUT_HOME,
    INPUT_VOLUME,
    INPUT_VOLUME_HOLD,
    INPUT_VOLUME_REPEAT,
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

typedef struct Input {
    KeyTracker keys;
    WheelSpeed wheel;
    bool volume_released[2];
} Input;

void input_init(Input *input);
void input_key(Input *input, HalKeyTransition transition);
void input_update(Input *input, uint32_t now_ms);
bool input_next(Input *input, InputAction *action);
