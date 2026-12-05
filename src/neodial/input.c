#include "neodial/input.h"

static const KeyConfig KEY_CONFIG = {
    .timing =
        {
            .long_press_ms = INPUT_OK_HOLD_MS,
        },
    .behaviors =
        {
            [KEY_VOLUME_UP] = KEY_BEHAVIOR_PRESS,
            [KEY_VOLUME_DOWN] = KEY_BEHAVIOR_PRESS,
            [KEY_PLAY] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_MENU] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_BACK] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_POWER] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_WHEEL_UP] = KEY_BEHAVIOR_PRESS,
            [KEY_WHEEL_DOWN] = KEY_BEHAVIOR_PRESS,
        },
    .long_press_ms =
        {
            [KEY_PLAY] = INPUT_OK_HOLD_MS,
            [KEY_POWER] = INPUT_POWER_HOLD_MS,
        },
};

static bool is_side(Key key)
{
    return key == KEY_VOLUME_UP || key == KEY_VOLUME_DOWN;
}

void input_init(Input *input)
{
    *input = (Input){0};
    key_tracker_init(&input->keys, &KEY_CONFIG);
    wheel_speed_init(&input->wheel, INPUT_FAST_CLICKS, INPUT_FAST_WINDOW_MS);
}

static void queue(Input *input, InputKind kind, uint32_t time_ms)
{
    if (input->pending_count < INPUT_PENDING) {
        input->pending[input->pending_count++] =
            (InputAction){.kind = kind, .direction = input->side.direction, .time_ms = time_ms};
    }
}

static void side_key(Input *input, HalKeyTransition transition)
{
    SideKey *side = &input->side;
    int direction = transition.key == KEY_VOLUME_UP ? 1 : -1;
    if (transition.pressed) {
        if (side->down && side->shown) {
            queue(input, INPUT_VOLUME_RELEASE, transition.time_ms);
        }
        *side = (SideKey){.down = true, .direction = direction, .down_ms = transition.time_ms};
        queue(input, INPUT_VOLUME, transition.time_ms);
        return;
    }
    if (!side->down || side->direction != direction) {
        return;
    }
    side->down = false;
    if (side->shown) {
        queue(input, INPUT_VOLUME_RELEASE, transition.time_ms);
    }
}

void input_key(Input *input, HalKeyTransition transition)
{
    if (is_side(transition.key)) {
        side_key(input, transition);
        return;
    }
    if (transition.pressed) {
        key_tracker_key_down(&input->keys, transition.key, transition.time_ms);
    } else {
        key_tracker_key_up(&input->keys, transition.key, transition.time_ms);
    }
}

void input_update(Input *input, uint32_t now_ms)
{
    key_tracker_update(&input->keys, now_ms);
    SideKey *side = &input->side;
    if (!side->down) {
        return;
    }
    uint32_t held = now_ms - side->down_ms;
    if (!side->shown && held >= INPUT_SKIP_SHOW_MS) {
        side->shown = true;
        queue(input, INPUT_SKIP_SHOW, now_ms);
    }
    if (!side->skipped && held >= INPUT_SKIP_HOLD_MS) {
        side->skipped = true;
        queue(input, INPUT_SKIP, now_ms);
    }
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
    case KEY_POWER:
        *action = (InputAction){.kind = held ? INPUT_POWER_HOLD : INPUT_POWER, .time_ms = time_ms};
        return true;
    case KEY_VOLUME_UP:
    case KEY_VOLUME_DOWN:
    case KEY_MENU:
    case KEY_BACK:
        return false;
    }
    return false;
}

static bool next_pending(Input *input, InputAction *action)
{
    if (input->pending_count == 0) {
        return false;
    }
    *action = input->pending[0];
    input->pending_count--;
    for (int index = 0; index < input->pending_count; index++) {
        input->pending[index] = input->pending[index + 1];
    }
    return true;
}

bool input_next(Input *input, InputAction *action)
{
    if (next_pending(input, action)) {
        return true;
    }
    KeyEvent event;
    uint32_t time_ms = 0;
    while (key_tracker_next_timed_event(&input->keys, &event, &time_ms)) {
        if (action_of(input, event, time_ms, action)) {
            return true;
        }
    }
    return false;
}
