#include "neodial/dac_keys.h"

static DacPress volume_steps(int direction, int steps)
{
    return (DacPress){
        .key = direction > 0 ? APP_DAC_KEY_VOLUME_UP : APP_DAC_KEY_VOLUME_DOWN,
        .count = steps,
    };
}

static DacPress once(AppDacKey key)
{
    return (DacPress){.key = key, .count = 1};
}

DacPress dac_press_of(InputAction action)
{
    switch (action.kind) {
    case INPUT_TURN:
        return volume_steps(action.direction, action.fast ? DAC_KEYS_FAST_STEPS : 1);
    case INPUT_VOLUME:
        return volume_steps(action.direction, 1);
    case INPUT_SKIP_SHOW:
        return volume_steps(-action.direction, 1);
    case INPUT_SKIP:
        return once(action.direction > 0 ? APP_DAC_KEY_NEXT : APP_DAC_KEY_PREVIOUS);
    case INPUT_OK:
        return once(APP_DAC_KEY_PLAY_PAUSE);
    case INPUT_HOME:
        return once(APP_DAC_KEY_LEAVE);
    case INPUT_POWER:
        return once(APP_DAC_KEY_SCREEN);
    case INPUT_VOLUME_RELEASE:
    case INPUT_POWER_HOLD:
        break;
    }
    return (DacPress){.key = APP_DAC_KEY_NONE, .count = 0};
}
