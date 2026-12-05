#include "check.h"
#include "neodial/awake.h"

static const AwakeTimes THIRTY_SECONDS_FIVE_MINUTES = {.screen_ms = 30000, .power_ms = 300000};

static void a_fresh_touch_stays_bright(void)
{
    Awake awake;
    awake_init(&awake, 1000);
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, true, 1000));
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, true, 25999));
}

static void the_screen_dims_five_seconds_before_it_goes_off(void)
{
    Awake awake;
    awake_init(&awake, 1000);
    CHECK_EQUAL(AWAKE_DIM, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, true, 26000));
    CHECK_EQUAL(AWAKE_DIM, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, true, 30999));
    CHECK_EQUAL(AWAKE_SCREEN_OFF, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, true, 31000));
}

static void a_short_timeout_dims_for_half_of_it(void)
{
    Awake awake;
    awake_init(&awake, 0);
    AwakeTimes times = {.screen_ms = 6000, .power_ms = 0};
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, times, true, 2999));
    CHECK_EQUAL(AWAKE_DIM, awake_step(&awake, times, true, 3000));
}

static void a_touch_brightens_again(void)
{
    Awake awake;
    awake_init(&awake, 0);
    CHECK_EQUAL(AWAKE_DIM, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, true, 27000));
    awake_touch(&awake, 27000);
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, true, 27001));
}

static void never_means_the_screen_stays_on(void)
{
    Awake awake;
    awake_init(&awake, 0);
    AwakeTimes times = {.screen_ms = 0, .power_ms = 0};
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, times, true, 4000000000u));
}

static void a_dark_screen_neither_dims_nor_goes_off_again(void)
{
    Awake awake;
    awake_init(&awake, 0);
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, false, 60000));
}

static void it_turns_off_after_sitting_still(void)
{
    Awake awake;
    awake_init(&awake, 0);
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, false, 299999));
    CHECK_EQUAL(AWAKE_POWER_OFF, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, false, 300000));
}

static void playing_keeps_it_on_but_lets_the_screen_go(void)
{
    Awake awake;
    awake_init(&awake, 0);
    for (uint32_t now = 0; now <= 600000; now += 1000) {
        awake_busy(&awake, now);
    }
    CHECK_EQUAL(AWAKE_SCREEN_OFF, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, true, 600000));
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, false, 600000));
    CHECK_EQUAL(AWAKE_POWER_OFF, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, false, 900000));
}

static void auto_off_set_to_off_never_turns_it_off(void)
{
    Awake awake;
    awake_init(&awake, 0);
    AwakeTimes times = {.screen_ms = 30000, .power_ms = 0};
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, times, false, 4000000000u));
}

static void the_clock_wrapping_does_not_turn_it_off(void)
{
    Awake awake;
    awake_init(&awake, 0xFFFFF000u);
    CHECK_EQUAL(AWAKE_BRIGHT, awake_step(&awake, THIRTY_SECONDS_FIVE_MINUTES, true, 0x00001000u));
}

int main(void)
{
    CHECK_RUN(a_fresh_touch_stays_bright, the_screen_dims_five_seconds_before_it_goes_off,
              a_short_timeout_dims_for_half_of_it, a_touch_brightens_again,
              never_means_the_screen_stays_on, a_dark_screen_neither_dims_nor_goes_off_again,
              it_turns_off_after_sitting_still, playing_keeps_it_on_but_lets_the_screen_go,
              auto_off_set_to_off_never_turns_it_off, the_clock_wrapping_does_not_turn_it_off);
}
