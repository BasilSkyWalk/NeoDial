#include "check.h"
#include "neodial/input.h"

enum {
    NO_ACTION = 99
};

static void press(Input *input, Key key, uint32_t time_ms)
{
    input_key(input, (HalKeyTransition){.key = key, .pressed = true, .time_ms = time_ms});
}

static void release(Input *input, Key key, uint32_t time_ms)
{
    input_key(input, (HalKeyTransition){.key = key, .pressed = false, .time_ms = time_ms});
}

static void click(Input *input, Key key, uint32_t time_ms)
{
    press(input, key, time_ms);
    release(input, key, time_ms);
}

static Input fresh(void)
{
    Input input;
    input_init(&input);
    return input;
}

static InputAction next(Input *input)
{
    InputAction action = {.kind = (InputKind)NO_ACTION};
    if (!input_next(input, &action)) {
        action.kind = (InputKind)NO_ACTION;
    }
    return action;
}

static void a_wheel_click_turns_one_step_its_way(void)
{
    Input input = fresh();
    click(&input, KEY_WHEEL_DOWN, 100);
    click(&input, KEY_WHEEL_UP, 500);
    InputAction down = next(&input);
    InputAction up = next(&input);
    CHECK_EQUAL(INPUT_TURN, down.kind);
    CHECK_EQUAL(1, down.direction);
    CHECK_EQUAL(100, down.time_ms);
    CHECK_EQUAL(-1, up.direction);
    CHECK(!down.fast);
}

static void the_fifth_click_within_350_ms_is_fast(void)
{
    Input input = fresh();
    for (uint32_t index = 0; index < 5; index++) {
        click(&input, KEY_WHEEL_DOWN, 1000 + index * 70);
    }
    for (int index = 0; index < 4; index++) {
        CHECK(!next(&input).fast);
    }
    CHECK(next(&input).fast);
}

static void ok_released_before_450_ms_is_a_tap(void)
{
    Input input = fresh();
    press(&input, KEY_PLAY, 0);
    input_update(&input, 449);
    release(&input, KEY_PLAY, 449);
    CHECK_EQUAL(INPUT_OK, next(&input).kind);
}

static void ok_held_450_ms_goes_home_without_a_tap(void)
{
    Input input = fresh();
    press(&input, KEY_PLAY, 0);
    input_update(&input, 450);
    release(&input, KEY_PLAY, 900);
    CHECK_EQUAL(INPUT_HOME, next(&input).kind);
    CHECK_EQUAL(NO_ACTION, next(&input).kind);
}

static void a_side_press_changes_the_volume_at_once(void)
{
    Input input = fresh();
    press(&input, KEY_VOLUME_UP, 10);
    InputAction action = next(&input);
    CHECK_EQUAL(INPUT_VOLUME, action.kind);
    CHECK_EQUAL(1, action.direction);
    CHECK_EQUAL(10, action.time_ms);
    input_update(&input, 200);
    release(&input, KEY_VOLUME_UP, 200);
    CHECK_EQUAL(NO_ACTION, next(&input).kind);
}

static void a_hold_shows_at_250_ms_and_skips_once_at_700_ms(void)
{
    Input input = fresh();
    press(&input, KEY_VOLUME_DOWN, 0);
    CHECK_EQUAL(INPUT_VOLUME, next(&input).kind);
    input_update(&input, 249);
    CHECK_EQUAL(NO_ACTION, next(&input).kind);
    input_update(&input, 250);
    InputAction shown = next(&input);
    CHECK_EQUAL(INPUT_SKIP_SHOW, shown.kind);
    CHECK_EQUAL(-1, shown.direction);
    input_update(&input, 700);
    CHECK_EQUAL(INPUT_SKIP, next(&input).kind);
    input_update(&input, 1500);
    CHECK_EQUAL(NO_ACTION, next(&input).kind);
    release(&input, KEY_VOLUME_DOWN, 1600);
    CHECK_EQUAL(INPUT_VOLUME_RELEASE, next(&input).kind);
}

static void letting_go_before_700_ms_never_skips(void)
{
    Input input = fresh();
    press(&input, KEY_VOLUME_UP, 0);
    input_update(&input, 300);
    release(&input, KEY_VOLUME_UP, 500);
    input_update(&input, 900);
    CHECK_EQUAL(INPUT_VOLUME, next(&input).kind);
    CHECK_EQUAL(INPUT_SKIP_SHOW, next(&input).kind);
    CHECK_EQUAL(INPUT_VOLUME_RELEASE, next(&input).kind);
    CHECK_EQUAL(NO_ACTION, next(&input).kind);
}

static void power_tap_and_hold_are_told_apart(void)
{
    Input input = fresh();
    click(&input, KEY_POWER, 0);
    press(&input, KEY_POWER, 100);
    input_update(&input, 2100);
    CHECK_EQUAL(INPUT_POWER, next(&input).kind);
    CHECK_EQUAL(INPUT_POWER_HOLD, next(&input).kind);
}

int main(void)
{
    CHECK_RUN(a_wheel_click_turns_one_step_its_way, the_fifth_click_within_350_ms_is_fast,
              ok_released_before_450_ms_is_a_tap, ok_held_450_ms_goes_home_without_a_tap,
              a_side_press_changes_the_volume_at_once,
              a_hold_shows_at_250_ms_and_skips_once_at_700_ms, letting_go_before_700_ms_never_skips,
              power_tap_and_hold_are_told_apart);
}
