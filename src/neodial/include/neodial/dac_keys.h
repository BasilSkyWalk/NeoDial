#pragma once

#include "app/app.h"
#include "neodial/input.h"

enum {
    DAC_KEYS_FAST_STEPS = 3
};

typedef struct DacPress {
    AppDacKey key;
    int count;
} DacPress;

DacPress dac_press_of(InputAction action);
