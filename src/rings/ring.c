#include "rings/ring.h"

#include "core/hash.h"
#include "hal/storage.h"

enum {
    MAGIC = 0x474E4952,
    BINS_AT = 4,
    HEARD_AT = BINS_AT + RING_BINS,
    MAGIC_AT = HEARD_AT + RING_HEARD_BYTES,
    VERSION_AT = MAGIC_AT + 4,
    CHECK_AT = RING_RECORD_BYTES - 4,
    FULL_SCALE_BITS = 30,
    Q8 = 256,
    DB_PER_BIT_Q8 = 771,
    LOUDEST = 255,
    HEARD_SHARE_OF_FIVE = 4
};

const char RING_FILE_PATH[] = "/.echo/rings.bin";

static void put_le32(uint8_t *bytes, uint32_t value)
{
    for (int index = 0; index < 4; index++) {
        bytes[index] = (uint8_t)(value >> (8 * index));
    }
}

static uint32_t le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

void ring_encode(const Ring *ring, uint8_t *record)
{
    for (int index = 0; index < RING_RECORD_BYTES; index++) {
        record[index] = 0;
    }
    put_le32(record, ring->key);
    for (int bin = 0; bin < RING_BINS; bin++) {
        record[BINS_AT + bin] = ring->bins[bin];
    }
    for (int index = 0; index < RING_HEARD_BYTES; index++) {
        record[HEARD_AT + index] = ring->heard[index];
    }
    put_le32(record + MAGIC_AT, MAGIC);
    record[VERSION_AT] = RING_VERSION;
    put_le32(record + CHECK_AT, hash_update(HASH_START, record, CHECK_AT));
}

bool ring_decode(const uint8_t *record, Ring *ring)
{
    if (le32(record + MAGIC_AT) != MAGIC || record[VERSION_AT] != RING_VERSION ||
        le32(record + CHECK_AT) != hash_update(HASH_START, record, CHECK_AT)) {
        return false;
    }
    ring->key = le32(record);
    for (int bin = 0; bin < RING_BINS; bin++) {
        ring->bins[bin] = record[BINS_AT + bin];
    }
    for (int index = 0; index < RING_HEARD_BYTES; index++) {
        ring->heard[index] = record[HEARD_AT + index];
    }
    return true;
}

static uint32_t slot_of(uint32_t key, int probe)
{
    uint32_t mixed = key ^ (key >> 15);
    return (mixed + (uint32_t)probe) & (RING_SLOTS - 1);
}

static bool read_slot(HalFile file, uint32_t slot, Ring *ring)
{
    uint8_t record[RING_RECORD_BYTES];
    return hal_file_read(file, slot * RING_RECORD_BYTES, record, sizeof record) &&
           ring_decode(record, ring);
}

static int find_slot(uint32_t key, Ring *found, bool *present)
{
    HalFile file;
    *present = false;
    if (!hal_file_open(&file, RING_FILE_PATH)) {
        return -1;
    }
    int free_probe = -1;
    for (int probe = 0; probe < RING_PROBES; probe++) {
        Ring ring;
        if (!read_slot(file, slot_of(key, probe), &ring)) {
            free_probe = probe;
            break;
        }
        if (ring.key == key) {
            *found = ring;
            *present = true;
            free_probe = probe;
            break;
        }
    }
    hal_file_close(&file);
    return free_probe < 0 ? 0 : free_probe;
}

bool ring_load(uint32_t key, Ring *ring)
{
    bool present = false;
    *ring = (Ring){.key = key};
    (void)find_slot(key, ring, &present);
    return present;
}

bool ring_save(const Ring *ring)
{
    Ring existing;
    bool present = false;
    int probe = find_slot(ring->key, &existing, &present);
    if (probe < 0) {
        HalReserveResult made = hal_file_reserve(RING_FILE_PATH, RING_SLOTS * RING_RECORD_BYTES);
        if (made != HAL_RESERVE_CREATED && made != HAL_RESERVE_EXISTS) {
            return false;
        }
        probe = 0;
    }
    uint8_t record[RING_RECORD_BYTES];
    ring_encode(ring, record);
    return hal_file_write_at(RING_FILE_PATH, slot_of(ring->key, probe) * RING_RECORD_BYTES, record,
                             sizeof record);
}

bool ring_heard(const Ring *ring, int bin)
{
    return bin >= 0 && bin < RING_BINS && (ring->heard[bin / 8] & (1u << (bin % 8))) != 0;
}

bool ring_any_heard(const Ring *ring)
{
    for (int index = 0; index < RING_HEARD_BYTES; index++) {
        if (ring->heard[index] != 0) {
            return true;
        }
    }
    return false;
}

static uint32_t log2_q8(uint32_t value)
{
    int top = 31 - __builtin_clz(value);
    uint32_t mantissa = top >= 8 ? value >> (top - 8) : value << (8 - top);
    return (uint32_t)top * Q8 + (mantissa & (Q8 - 1));
}

uint8_t ring_loudness(uint64_t mean_square)
{
    if (mean_square == 0) {
        return 0;
    }
    uint32_t value =
        mean_square >> FULL_SCALE_BITS != 0 ? (1u << FULL_SCALE_BITS) : (uint32_t)mean_square;
    int32_t below = (int32_t)(FULL_SCALE_BITS * Q8 - log2_q8(value)) * DB_PER_BIT_Q8 / Q8;
    int32_t level = (RING_FLOOR_DB * Q8 - below) * LOUDEST / (RING_FLOOR_DB * Q8);
    return (uint8_t)(level < 1 ? 1 : (level > LOUDEST ? LOUDEST : level));
}

int ring_bin_of(uint32_t position_ms, uint32_t duration_ms)
{
    if (duration_ms == 0) {
        return 0;
    }
    uint64_t bin = (uint64_t)position_ms * RING_BINS / duration_ms;
    return bin >= RING_BINS ? RING_BINS - 1 : (int)bin;
}

static void start_bin(RingCapture *capture, uint32_t position_ms)
{
    capture->bin = ring_bin_of(position_ms, capture->duration_ms);
    capture->bin_heard_ms = 0;
    capture->sum = 0;
    capture->frames = 0;
}

void ring_capture_begin(RingCapture *capture, uint32_t key, uint32_t duration_ms,
                        uint32_t position_ms, uint32_t now_ms)
{
    *capture = (RingCapture){.active = key != 0 && duration_ms > 0,
                             .duration_ms = duration_ms,
                             .last_position_ms = position_ms,
                             .saved_ms = now_ms};
    (void)ring_load(key, &capture->ring);
    start_bin(capture, position_ms);
}

static void finish_bin(RingCapture *capture)
{
    uint32_t length = capture->duration_ms / RING_BINS;
    if (length == 0 || capture->frames == 0 ||
        capture->bin_heard_ms * 5 < length * HEARD_SHARE_OF_FIVE) {
        return;
    }
    Ring *ring = &capture->ring;
    ring->bins[capture->bin] = ring_loudness(capture->sum / capture->frames);
    ring->heard[capture->bin / 8] =
        (uint8_t)(ring->heard[capture->bin / 8] | 1u << (capture->bin % 8));
    capture->dirty = true;
}

void ring_capture_feed(RingCapture *capture, uint32_t position_ms, uint64_t sum, uint32_t frames)
{
    if (!capture->active) {
        return;
    }
    uint32_t last = capture->last_position_ms;
    capture->last_position_ms = position_ms;
    if (position_ms < last || position_ms - last > RING_JUMP_MS) {
        start_bin(capture, position_ms);
        return;
    }
    uint32_t step = position_ms - last;
    int bin = ring_bin_of(position_ms, capture->duration_ms);
    if (bin != capture->bin) {
        finish_bin(capture);
        start_bin(capture, position_ms);
    }
    capture->bin_heard_ms += step;
    capture->sum += sum;
    capture->frames += frames;
}

bool ring_capture_due(const RingCapture *capture, uint32_t now_ms)
{
    return capture->dirty && now_ms - capture->saved_ms >= RING_SAVE_EVERY_MS;
}

void ring_capture_flush(RingCapture *capture, uint32_t now_ms)
{
    if (capture->dirty && ring_save(&capture->ring)) {
        capture->dirty = false;
    }
    capture->saved_ms = now_ms;
}

void ring_capture_end(RingCapture *capture, uint32_t now_ms)
{
    if (!capture->active) {
        return;
    }
    if (capture->last_position_ms <= capture->duration_ms &&
        capture->duration_ms - capture->last_position_ms < RING_JUMP_MS) {
        capture->bin_heard_ms += capture->duration_ms - capture->last_position_ms;
    }
    finish_bin(capture);
    ring_capture_flush(capture, now_ms);
    capture->active = false;
}
