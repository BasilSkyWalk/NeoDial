#include "fosios/input.h"

static const KeyConfig KEY_CONFIG = {
    .timing =
        {
            .long_press_ms = INPUT_OK_HOLD_MS,
            .repeat_delay_ms = INPUT_VOLUME_HOLD_MS,
            .repeat_interval_ms = INPUT_VOLUME_REPEAT_MS,
        },
    .behaviors =
        {
            [KEY_VOLUME_UP] = KEY_BEHAVIOR_TAP_HOLD_REPEAT,
            [KEY_VOLUME_DOWN] = KEY_BEHAVIOR_TAP_HOLD_REPEAT,
            [KEY_PLAY] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_MENU] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_BACK] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_POWER] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_WHEEL_UP] = KEY_BEHAVIOR_PRESS,
            [KEY_WHEEL_DOWN] = KEY_BEHAVIOR_PRESS,
        },
    .long_press_ms =
        {
            [KEY_VOLUME_UP] = INPUT_VOLUME_HOLD_MS,
            [KEY_VOLUME_DOWN] = INPUT_VOLUME_HOLD_MS,
            [KEY_PLAY] = INPUT_OK_HOLD_MS,
            [KEY_POWER] = INPUT_POWER_HOLD_MS,
        },
};

static bool is_volume(Key key)
{
    return key == KEY_VOLUME_UP || key == KEY_VOLUME_DOWN;
}

static int volume_slot(Key key)
{
    return key == KEY_VOLUME_UP ? 0 : 1;
}

static int volume_direction(Key key)
{
    return key == KEY_VOLUME_UP ? 1 : -1;
}

void input_init(Input *input)
{
    *input = (Input){0};
    key_tracker_init(&input->keys, &KEY_CONFIG);
    wheel_speed_init(&input->wheel, INPUT_FAST_CLICKS, INPUT_FAST_WINDOW_MS);
}

void input_key(Input *input, HalKeyTransition transition)
{
    if (transition.pressed) {
        key_tracker_key_down(&input->keys, transition.key, transition.time_ms);
        return;
    }
    const KeyState *state = &input->keys.states[transition.key];
    bool was_held = state->held && state->long_press_sent;
    key_tracker_key_up(&input->keys, transition.key, transition.time_ms);
    if (is_volume(transition.key) && was_held) {
        input->volume_released[volume_slot(transition.key)] = true;
    }
}

void input_update(Input *input, uint32_t now_ms)
{
    key_tracker_update(&input->keys, now_ms);
}

static InputAction volume_action(KeyEvent event, uint32_t time_ms)
{
    InputAction action = {.direction = volume_direction(event.key), .time_ms = time_ms};
    if (event.gesture == KEY_GESTURE_PRESS) {
        action.kind = INPUT_VOLUME;
    } else if (event.gesture == KEY_GESTURE_LONG_PRESS) {
        action.kind = INPUT_VOLUME_HOLD;
    } else {
        action.kind = INPUT_VOLUME_REPEAT;
    }
    return action;
}

static bool action_of(Input *input, KeyEvent event, uint32_t time_ms, InputAction *action)
{
    bool held = event.gesture == KEY_GESTURE_LONG_PRESS;
    switch (event.key) {
    case KEY_WHEEL_UP:
    case KEY_WHEEL_DOWN:
        *action = (InputAction){.kind = INPUT_TURN,
                                .direction = event.key == KEY_WHEEL_DOWN ? 1 : -1,
                                .fast = wheel_speed_click(&input->wheel, time_ms),
                                .time_ms = time_ms};
        return true;
    case KEY_PLAY:
        *action = (InputAction){.kind = held ? INPUT_HOME : INPUT_OK, .time_ms = time_ms};
        return true;
    case KEY_VOLUME_UP:
    case KEY_VOLUME_DOWN:
        *action = volume_action(event, time_ms);
        return true;
    case KEY_POWER:
        *action = (InputAction){.kind = held ? INPUT_POWER_HOLD : INPUT_POWER, .time_ms = time_ms};
        return true;
    case KEY_MENU:
    case KEY_BACK:
        return false;
    }
    return false;
}

static bool next_release(Input *input, InputAction *action)
{
    for (int slot = 0; slot < 2; slot++) {
        if (input->volume_released[slot]) {
            input->volume_released[slot] = false;
            *action = (InputAction){.kind = INPUT_VOLUME_RELEASE, .direction = slot == 0 ? 1 : -1};
            return true;
        }
    }
    return false;
}

bool input_next(Input *input, InputAction *action)
{
    KeyEvent event;
    uint32_t time_ms = 0;
    while (key_tracker_next_timed_event(&input->keys, &event, &time_ms)) {
        if (action_of(input, event, time_ms, action)) {
            return true;
        }
    }
    return next_release(input, action);
}
