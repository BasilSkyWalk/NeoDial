#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    AWAKE_DIM_MS = 5000
};

typedef enum AwakeStep {
    AWAKE_BRIGHT,
    AWAKE_DIM,
    AWAKE_SCREEN_OFF,
    AWAKE_POWER_OFF
} AwakeStep;

typedef struct Awake {
    uint32_t touched_ms;
    uint32_t busy_ms;
} Awake;

typedef struct AwakeTimes {
    uint32_t screen_ms;
    uint32_t power_ms;
} AwakeTimes;

void awake_init(Awake *awake, uint32_t now_ms);
void awake_touch(Awake *awake, uint32_t now_ms);
void awake_busy(Awake *awake, uint32_t now_ms);
AwakeStep awake_step(const Awake *awake, AwakeTimes times, bool screen_on, uint32_t now_ms);
