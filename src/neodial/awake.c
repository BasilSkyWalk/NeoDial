#include "neodial/awake.h"

void awake_init(Awake *awake, uint32_t now_ms)
{
    *awake = (Awake){.touched_ms = now_ms, .busy_ms = now_ms};
}

void awake_touch(Awake *awake, uint32_t now_ms)
{
    awake->touched_ms = now_ms;
    awake->busy_ms = now_ms;
}

void awake_busy(Awake *awake, uint32_t now_ms)
{
    awake->busy_ms = now_ms;
}

static uint32_t dim_lead(uint32_t screen_ms)
{
    return screen_ms / 2 < AWAKE_DIM_MS ? screen_ms / 2 : AWAKE_DIM_MS;
}

AwakeStep awake_step(const Awake *awake, AwakeTimes times, bool screen_on, uint32_t now_ms)
{
    if (times.power_ms != 0 && now_ms - awake->busy_ms >= times.power_ms) {
        return AWAKE_POWER_OFF;
    }
    if (!screen_on || times.screen_ms == 0) {
        return AWAKE_BRIGHT;
    }
    uint32_t idle_ms = now_ms - awake->touched_ms;
    if (idle_ms >= times.screen_ms) {
        return AWAKE_SCREEN_OFF;
    }
    return idle_ms >= times.screen_ms - dim_lead(times.screen_ms) ? AWAKE_DIM : AWAKE_BRIGHT;
}
