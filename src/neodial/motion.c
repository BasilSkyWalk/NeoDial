#include "neodial/motion.h"

enum {
    MAX_STEP_MS = 100
};

uint32_t motion_ease_fraction(uint32_t elapsed_ms, bool reduced)
{
    if (reduced) {
        return MOTION_FRACTION_ONE;
    }
    if (elapsed_ms > MAX_STEP_MS) {
        elapsed_ms = MAX_STEP_MS;
    }
    int64_t one = MOTION_FRACTION_ONE;
    int64_t x = (int64_t)elapsed_ms * MOTION_EASE_RATE * one / 1000;
    int64_t series = one + x + x * x / (2 * one) + x * x / one * x / (6 * one);
    int64_t remaining = one * one / series;
    return (uint32_t)(one - remaining);
}

int32_t motion_approach(int32_t position, int32_t target, uint32_t fraction)
{
    int64_t moved = (int64_t)(target - position) * fraction / MOTION_FRACTION_ONE;
    if (moved == 0) {
        return target;
    }
    int32_t next = position + (int32_t)moved;
    int32_t gap = target - next;
    return gap <= MOTION_SNAP && gap >= -MOTION_SNAP ? target : next;
}

void slide_start(Slide *slide, int direction, uint32_t now_ms, bool reduced)
{
    *slide = (Slide){.active = !reduced, .direction = direction, .started_ms = now_ms};
}

int slide_offset(Slide *slide, int width, uint32_t now_ms)
{
    uint32_t elapsed = now_ms - slide->started_ms;
    if (!slide->active || elapsed >= MOTION_SLIDE_MS) {
        slide->active = false;
        return 0;
    }
    int64_t left = MOTION_SLIDE_MS - elapsed;
    int64_t cube = left * left * left;
    int64_t whole = (int64_t)MOTION_SLIDE_MS * MOTION_SLIDE_MS * MOTION_SLIDE_MS;
    int64_t travelled = width - width * cube / whole;
    return (int)(width - travelled);
}
