#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    RING_BINS = 96,
    RING_HEARD_BYTES = RING_BINS / 8,
    RING_RECORD_BYTES = 128,
    RING_SLOTS = 32768,
    RING_PROBES = 8,
    RING_VERSION = 1,
    RING_SAVE_EVERY_MS = 10000,
    RING_JUMP_MS = 1500,
    RING_FLOOR_DB = 48
};

extern const char RING_FILE_PATH[];

typedef struct Ring {
    uint32_t key;
    uint8_t bins[RING_BINS];
    uint8_t heard[RING_HEARD_BYTES];
} Ring;

typedef struct RingCapture {
    Ring ring;
    bool active;
    bool dirty;
    uint32_t duration_ms;
    int bin;
    uint32_t bin_heard_ms;
    uint64_t sum;
    uint32_t frames;
    uint32_t last_position_ms;
    uint32_t saved_ms;
} RingCapture;

void ring_encode(const Ring *ring, uint8_t *record);
bool ring_decode(const uint8_t *record, Ring *ring);
bool ring_load(uint32_t key, Ring *ring);
bool ring_save(const Ring *ring);
bool ring_heard(const Ring *ring, int bin);
bool ring_any_heard(const Ring *ring);
uint8_t ring_loudness(uint64_t mean_square);
int ring_bin_of(uint32_t position_ms, uint32_t duration_ms);

void ring_capture_begin(RingCapture *capture, uint32_t key, uint32_t duration_ms,
                        uint32_t position_ms, uint32_t now_ms);
void ring_capture_feed(RingCapture *capture, uint32_t position_ms, uint64_t sum, uint32_t frames);
bool ring_capture_due(const RingCapture *capture, uint32_t now_ms);
void ring_capture_flush(RingCapture *capture, uint32_t now_ms);
void ring_capture_end(RingCapture *capture, uint32_t now_ms);
