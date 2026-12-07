#include "check.h"
#include "neodial/dac_keys.h"

static DacPress press_of(InputKind kind, int direction, bool fast)
{
    return dac_press_of((InputAction){.kind = kind, .direction = direction, .fast = fast});
}

static void turning_the_wheel_changes_the_volume(void)
{
    DacPress louder = press_of(INPUT_TURN, 1, false);
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, louder.key);
    CHECK_EQUAL(1, louder.count);
    DacPress quieter = press_of(INPUT_TURN, -1, false);
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_DOWN, quieter.key);
    CHECK_EQUAL(1, quieter.count);
}

static void a_fast_spin_moves_the_volume_further(void)
{
    DacPress fast = press_of(INPUT_TURN, 1, true);
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, fast.key);
    CHECK_EQUAL(DAC_KEYS_FAST_STEPS, fast.count);
}

static void a_side_tap_is_one_volume_step(void)
{
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, press_of(INPUT_VOLUME, 1, false).key);
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_DOWN, press_of(INPUT_VOLUME, -1, false).key);
}

static void a_side_hold_takes_back_its_step_and_skips(void)
{
    DacPress undo = press_of(INPUT_SKIP_SHOW, 1, false);
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_DOWN, undo.key);
    CHECK_EQUAL(1, undo.count);
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, press_of(INPUT_SKIP_SHOW, -1, false).key);
    CHECK_EQUAL(APP_DAC_KEY_NEXT, press_of(INPUT_SKIP, 1, false).key);
    CHECK_EQUAL(APP_DAC_KEY_PREVIOUS, press_of(INPUT_SKIP, -1, false).key);
}

static void ok_pauses_and_holding_ok_leaves(void)
{
    CHECK_EQUAL(APP_DAC_KEY_PLAY_PAUSE, press_of(INPUT_OK, 0, false).key);
    CHECK_EQUAL(APP_DAC_KEY_LEAVE, press_of(INPUT_HOME, 0, false).key);
}

static void power_turns_the_screen_off_and_on(void)
{
    CHECK_EQUAL(APP_DAC_KEY_SCREEN, press_of(INPUT_POWER, 0, false).key);
}

static void releases_and_power_holds_do_nothing(void)
{
    DacPress release = press_of(INPUT_VOLUME_RELEASE, 1, false);
    CHECK_EQUAL(APP_DAC_KEY_NONE, release.key);
    CHECK_EQUAL(0, release.count);
    CHECK_EQUAL(0, press_of(INPUT_POWER_HOLD, 0, false).count);
}

int main(void)
{
    static const CheckCase cases[] = {
        turning_the_wheel_changes_the_volume, a_fast_spin_moves_the_volume_further,
        a_side_tap_is_one_volume_step,        a_side_hold_takes_back_its_step_and_skips,
        ok_pauses_and_holding_ok_leaves,      power_turns_the_screen_off_and_on,
        releases_and_power_holds_do_nothing,
    };
    return check_run(cases, (int)(sizeof cases / sizeof cases[0]));
}
