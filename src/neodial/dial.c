#include "neodial/dial.h"

#include "neodial/motion.h"

static int floor_div(int value, int divisor)
{
    int quotient = value / divisor;
    return value % divisor != 0 && value < 0 ? quotient - 1 : quotient;
}

static int clamp(int value, int low, int high)
{
    return value < low ? low : (value > high ? high : value);
}

void dial_init(Dial *dial)
{
    *dial = (Dial){.grab_track = -1};
}

DialStop dial_stop(const Dial *dial)
{
    return (DialStop)(dial->stop - floor_div(dial->stop, DIAL_STOPS) * DIAL_STOPS);
}

int dial_modes(bool single_album, DialMode current, DialMode *modes)
{
    int count = 0;
    for (int mode = 0; mode < DIAL_MODES; mode++) {
        if (mode != DIAL_MODE_SHUFFLE_ALBUMS || !single_album || current == (DialMode)mode) {
            modes[count++] = (DialMode)mode;
        }
    }
    return count;
}

DialMode dial_mode_of(unsigned shuffle, unsigned repeat)
{
    if (shuffle != 0u) {
        return shuffle == 1u ? DIAL_MODE_SHUFFLE_SONGS : DIAL_MODE_SHUFFLE_ALBUMS;
    }
    if (repeat == 0u) {
        return DIAL_MODE_OFF;
    }
    return repeat == 1u ? DIAL_MODE_REPEAT_ONE : DIAL_MODE_REPEAT_ALL;
}

uint32_t dial_marker_ms(const Dial *dial, int marker)
{
    int64_t at = (int64_t)dial->marker_start_ms + (int64_t)marker * dial->step_ms;
    return at < 0 ? 0 : (at > dial->last_ms ? dial->last_ms : (uint32_t)at);
}

bool dial_showing_volume(const Dial *dial, uint32_t now_ms)
{
    return dial->up && (int32_t)(dial->volume_until_ms - now_ms) > 0;
}

static uint32_t grab_idle_ms(const Dial *dial)
{
    return dial->grab == DIAL_GRAB_QUEUE ? DIAL_QUEUE_IDLE_MS : DIAL_GRAB_IDLE_MS;
}

bool dial_waiting(const Dial *dial)
{
    return (dial->grab == DIAL_GRAB_POSITION && dial->marker != dial->applied) ||
           (dial->grab == DIAL_GRAB_MODE && dial->mode != dial->applied);
}

uint8_t dial_release_alpha(const Dial *dial, uint32_t now_ms)
{
    uint32_t quiet = now_ms - dial->touched_ms;
    uint32_t idle = grab_idle_ms(dial);
    if (dial->grab == DIAL_FREE || quiet + DIAL_RELEASE_FADE_MS <= idle) {
        return 255;
    }
    uint32_t into = quiet + DIAL_RELEASE_FADE_MS - idle;
    into = into > DIAL_RELEASE_FADE_MS ? DIAL_RELEASE_FADE_MS : into;
    return (uint8_t)(255 - into * (255 - DIAL_RELEASE_ALPHA) / DIAL_RELEASE_FADE_MS);
}

static DialResult apply(Dial *dial)
{
    if (!dial_waiting(dial)) {
        return (DialResult){.effect = DIAL_NOTHING};
    }
    if (dial->grab == DIAL_GRAB_POSITION) {
        dial->applied = dial->marker;
        return (DialResult){.effect = DIAL_SEEK, .position_ms = dial_marker_ms(dial, dial->marker)};
    }
    dial->applied = dial->mode;
    return (DialResult){.effect = DIAL_SET_MODE, .mode = dial->modes[dial->mode]};
}

static void spring_back(Dial *dial)
{
    dial->stop = floor_div(dial->stop + 2, DIAL_STOPS) * DIAL_STOPS;
}

void dial_let_go(Dial *dial, uint32_t now_ms)
{
    dial->grab = DIAL_FREE;
    dial->touched_ms = now_ms;
    dial->queue = 0;
    spring_back(dial);
}

void dial_drop(Dial *dial)
{
    dial->up = false;
    dial->volume_only = false;
    dial->volume_until_ms = 0;
    dial->grab = DIAL_FREE;
    dial->queue = 0;
    spring_back(dial);
}

static void grab_position(Dial *dial, const DialContext *context)
{
    uint32_t step = context->duration_ms / DIAL_SEEK_TICKS;
    step = step > DIAL_SEEK_MAX_MS ? DIAL_SEEK_MAX_MS : step;
    dial->step_ms = step < DIAL_SEEK_MIN_MS ? DIAL_SEEK_MIN_MS : step;
    dial->last_ms = context->duration_ms > DIAL_TAIL_MS ? context->duration_ms - DIAL_TAIL_MS : 0;
    uint32_t start = context->position_ms < dial->last_ms ? context->position_ms : dial->last_ms;
    dial->marker_start_ms = start;
    dial->marker = 0;
    dial->applied = 0;
    dial->marker_shown = 0;
    dial->marker_low = -(int)((start + dial->step_ms - 1) / dial->step_ms);
    dial->marker_high = (int)((dial->last_ms - start + dial->step_ms - 1) / dial->step_ms);
    dial->grab = DIAL_GRAB_POSITION;
}

static void grab_mode(Dial *dial, const DialContext *context)
{
    dial->mode_count = dial_modes(context->single_album, context->mode, dial->modes);
    dial->mode = 0;
    for (int index = 0; index < dial->mode_count; index++) {
        dial->mode = dial->modes[index] == context->mode ? index : dial->mode;
    }
    dial->applied = dial->mode;
    dial->mode_shown = dial->mode * MOTION_ONE;
    dial->grab = DIAL_GRAB_MODE;
}

void dial_turn(Dial *dial, int direction, bool fast, const DialContext *context)
{
    dial->touched_ms = context->now_ms;
    if (!dial->up || dial->volume_only) {
        dial->up = true;
        dial->volume_only = false;
        dial->volume_until_ms = context->now_ms;
        return;
    }
    dial->volume_until_ms = context->now_ms;
    int steps = direction * (fast ? DIAL_FAST_STEPS : 1);
    switch (dial->grab) {
    case DIAL_FREE:
        dial->stop += direction;
        return;
    case DIAL_GRAB_POSITION:
        dial->marker = clamp(dial->marker + steps, dial->marker_low, dial->marker_high);
        return;
    case DIAL_GRAB_QUEUE:
        dial->queue = clamp(dial->queue + direction, -context->earlier, context->later);
        return;
    case DIAL_GRAB_MODE:
        dial->mode = clamp(dial->mode + direction, 0, dial->mode_count - 1);
        return;
    }
}

static DialResult grab_stop(Dial *dial, const DialContext *context)
{
    dial->grab_track = context->track;
    switch (dial_stop(dial)) {
    case DIAL_STOP_PLAY:
        return (DialResult){.effect = DIAL_PAUSE};
    case DIAL_STOP_POSITION:
        grab_position(dial, context);
        break;
    case DIAL_STOP_QUEUE:
        dial->queue = 0;
        dial->queue_shown = 0;
        dial->grab = DIAL_GRAB_QUEUE;
        break;
    case DIAL_STOP_MODE:
        if (context->station) {
            return (DialResult){.effect = DIAL_NOT_ON_STATION};
        }
        grab_mode(dial, context);
        break;
    case DIAL_STOP_FAVOURITE:
        spring_back(dial);
        return (DialResult){.effect = DIAL_FAVOURITE};
    }
    return (DialResult){.effect = DIAL_NOTHING};
}

static DialResult release(Dial *dial, const DialContext *context)
{
    DialResult result = {.effect = DIAL_NOTHING};
    switch (dial->grab) {
    case DIAL_FREE:
        return grab_stop(dial, context);
    case DIAL_GRAB_POSITION:
    case DIAL_GRAB_MODE:
        result = apply(dial);
        break;
    case DIAL_GRAB_QUEUE:
        if (dial->queue != 0) {
            result = (DialResult){.effect = DIAL_PLAY_NOW, .queue_offset = dial->queue};
        }
        break;
    }
    dial_let_go(dial, context->now_ms);
    return result;
}

DialResult dial_ok(Dial *dial, const DialContext *context)
{
    if (!dial->up || dial->volume_only) {
        return (DialResult){.effect = DIAL_PAUSE};
    }
    dial->touched_ms = context->now_ms;
    dial->volume_until_ms = context->now_ms;
    return release(dial, context);
}

void dial_show_volume(Dial *dial, int volume, uint32_t now_ms)
{
    dial->volume = volume;
    dial->volume_until_ms = now_ms + DIAL_VOLUME_MS;
    if (!dial->up) {
        dial->up = true;
        dial->volume_only = true;
        dial->volume_shown = volume * MOTION_ONE;
    }
    if (dial->volume_only) {
        dial->touched_ms = now_ms;
    }
}

void dial_hide_volume(Dial *dial, uint32_t now_ms)
{
    dial->volume_until_ms = now_ms;
    if (dial->volume_only) {
        dial->up = false;
        dial->volume_only = false;
    }
}

static bool settled(const Dial *dial)
{
    return dial->rise == (dial->up ? MOTION_ONE : 0) &&
           dial->stop_shown == dial->stop * MOTION_ONE &&
           dial->volume_shown == dial->volume * MOTION_ONE &&
           dial->marker_shown == dial->marker * MOTION_ONE &&
           dial->queue_shown == dial->queue * MOTION_ONE &&
           dial->mode_shown == dial->mode * MOTION_ONE;
}

DialResult dial_update(Dial *dial, const DialContext *context, uint32_t fraction)
{
    uint32_t now = context->now_ms;
    DialResult result = {.effect = DIAL_NOTHING};
    if (dial->grab != DIAL_FREE && context->track != dial->grab_track) {
        dial_let_go(dial, now);
    }
    uint32_t quiet = now - dial->touched_ms;
    if (dial->grab != DIAL_FREE && quiet >= DIAL_SETTLE_MS) {
        result = apply(dial);
    }
    if (dial->grab != DIAL_FREE && quiet >= grab_idle_ms(dial)) {
        dial_drop(dial);
    }
    bool volume_over = (int32_t)(now - dial->volume_until_ms) >= 0;
    if (dial->up && dial->volume_only && volume_over) {
        dial_drop(dial);
    } else if (dial->up && dial->grab == DIAL_FREE && volume_over &&
               now - dial->touched_ms >= DIAL_IDLE_MS) {
        dial_drop(dial);
    }
    dial->rise = motion_approach(dial->rise, dial->up ? MOTION_ONE : 0, fraction);
    dial->stop_shown = motion_approach(dial->stop_shown, dial->stop * MOTION_ONE, fraction);
    dial->volume_shown = motion_approach(dial->volume_shown, dial->volume * MOTION_ONE, fraction);
    dial->marker_shown = motion_approach(dial->marker_shown, dial->marker * MOTION_ONE, fraction);
    dial->queue_shown = motion_approach(dial->queue_shown, dial->queue * MOTION_ONE, fraction);
    dial->mode_shown = motion_approach(dial->mode_shown, dial->mode * MOTION_ONE, fraction);
    return result;
}

bool dial_animating(const Dial *dial, uint32_t now_ms)
{
    (void)now_ms;
    return !settled(dial) || dial->up;
}
