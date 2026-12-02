#include "radio/schedule.h"

static uint32_t mix(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return value;
}

uint32_t schedule_seed(uint32_t station, uint32_t day, uint32_t cycle)
{
    return mix(mix(station * 0x9E3779B9u) ^ mix(day + 0x632BE5ABu) ^ mix(cycle * 0x85EBCA6Bu));
}

static void start_cycle(ScheduleWalk *walk, uint32_t count, uint32_t cycle)
{
    walk->cycle = cycle;
    walk->order = permutation_make(count, schedule_seed(walk->station, walk->day, cycle));
    walk->next_member = 0;
}

void schedule_begin(ScheduleWalk *walk, ScheduleSource source, uint32_t station, uint32_t day)
{
    *walk = (ScheduleWalk){.station = station, .day = day};
    start_cycle(walk, source.count, 0);
}

static bool take(ScheduleWalk *walk, ScheduleSource source, uint32_t *member)
{
    if (walk->held) {
        walk->held = false;
        *member = walk->held_member;
        return true;
    }
    if (walk->next_member >= source.count) {
        start_cycle(walk, source.count, walk->cycle + 1);
    }
    *member = permutation_at(&walk->order, walk->next_member++);
    return true;
}

static bool read_song(ScheduleSource source, uint32_t member, ScheduleSong *song)
{
    if (!source.song_at(source.context, member, song)) {
        return false;
    }
    if (song->duration_ms < SCHEDULE_SHORTEST_MS) {
        song->duration_ms = SCHEDULE_SHORTEST_MS;
    }
    return true;
}

static bool pick(ScheduleWalk *walk, ScheduleSource source, ScheduleSong *song)
{
    uint32_t member;
    if (!take(walk, source, &member) || !read_song(source, member, song)) {
        return false;
    }
    bool repeats = walk->started && song->artist == walk->last_artist;
    if (!repeats || walk->held || walk->next_member >= source.count) {
        return true;
    }
    uint32_t other = permutation_at(&walk->order, walk->next_member++);
    ScheduleSong swapped;
    if (!read_song(source, other, &swapped)) {
        return false;
    }
    walk->held = true;
    walk->held_member = member;
    *song = swapped;
    return true;
}

bool schedule_step(ScheduleWalk *walk, ScheduleSource source)
{
    if (source.count == 0) {
        return false;
    }
    ScheduleSong song;
    if (!pick(walk, source, &song)) {
        return false;
    }
    if (walk->started) {
        walk->start_ms += walk->song.duration_ms;
    }
    walk->song = song;
    walk->last_artist = song.artist;
    walk->started = true;
    return true;
}

bool schedule_at(ScheduleWalk *walk, ScheduleSource source, uint32_t station, uint32_t day,
                 uint32_t ms_since_midnight, SchedulePlace *place)
{
    bool reusable = walk->started && walk->station == station && walk->day == day &&
                    walk->start_ms <= ms_since_midnight;
    if (!reusable) {
        schedule_begin(walk, source, station, day);
        if (!schedule_step(walk, source)) {
            return false;
        }
    }
    while (ms_since_midnight >= walk->start_ms + walk->song.duration_ms) {
        if (!schedule_step(walk, source)) {
            return false;
        }
    }
    *place = (SchedulePlace){.song = walk->song,
                             .start_ms = walk->start_ms,
                             .offset_ms = ms_since_midnight - walk->start_ms};
    return true;
}
