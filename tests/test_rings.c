#include "check.h"
#include "memory_files.h"
#include "rings/ring.h"

enum {
    SONG_MS = 96000,
    STEP_MS = 100,
    FRAMES_PER_STEP = 4410,
    LOUD = 1u << 28,
    QUIET = 1u << 20
};

static void play(RingCapture *capture, uint32_t from_ms, uint32_t to_ms, uint64_t mean_square)
{
    for (uint32_t position = from_ms + STEP_MS; position <= to_ms; position += STEP_MS) {
        ring_capture_feed(capture, position, mean_square * FRAMES_PER_STEP, FRAMES_PER_STEP);
    }
}

static void a_record_survives_encoding(void)
{
    Ring ring = {.key = 0x12345678};
    ring.bins[3] = 200;
    ring.heard[0] = 0x08;
    uint8_t record[RING_RECORD_BYTES];
    ring_encode(&ring, record);
    Ring back;
    CHECK(ring_decode(record, &back));
    CHECK_EQUAL(ring.key, back.key);
    CHECK_EQUAL(200, back.bins[3]);
    CHECK(ring_heard(&back, 3));
    CHECK(!ring_heard(&back, 4));
    record[50] ^= 1;
    CHECK(!ring_decode(record, &back));
}

static void louder_audio_draws_longer_bars(void)
{
    CHECK_EQUAL(0, ring_loudness(0));
    CHECK_EQUAL(255, ring_loudness(1u << 30));
    CHECK(ring_loudness(LOUD) > ring_loudness(QUIET));
    CHECK(ring_loudness(QUIET) > 0);
    CHECK_EQUAL(1, ring_loudness(1));
}

static void listening_fills_the_bins_it_heard(void)
{
    memory_files_reset();
    RingCapture capture;
    ring_capture_begin(&capture, 77, SONG_MS, 0, 0);
    play(&capture, 0, 10000, LOUD);
    CHECK(ring_heard(&capture.ring, 0));
    CHECK(ring_heard(&capture.ring, 8));
    CHECK(!ring_heard(&capture.ring, 10));
    CHECK(capture.dirty);
    CHECK(ring_capture_due(&capture, RING_SAVE_EVERY_MS));
    ring_capture_flush(&capture, RING_SAVE_EVERY_MS);
    Ring saved;
    CHECK(ring_load(77, &saved));
    CHECK(ring_heard(&saved, 5));
    CHECK_EQUAL(capture.ring.bins[5], saved.bins[5]);
}

static void skipped_parts_stay_unheard(void)
{
    memory_files_reset();
    RingCapture capture;
    ring_capture_begin(&capture, 5, SONG_MS, 0, 0);
    play(&capture, 0, 3000, LOUD);
    ring_capture_feed(&capture, 40000, 0, 0);
    play(&capture, 40000, 45000, QUIET);
    CHECK(ring_heard(&capture.ring, 1));
    CHECK(!ring_heard(&capture.ring, 10));
    CHECK(!ring_heard(&capture.ring, 39));
    CHECK(ring_heard(&capture.ring, 41));
    CHECK(capture.ring.bins[1] > capture.ring.bins[41]);
}

static void a_part_heard_briefly_is_not_kept(void)
{
    memory_files_reset();
    RingCapture capture;
    ring_capture_begin(&capture, 9, SONG_MS, 500, 0);
    play(&capture, 500, 1500, LOUD);
    CHECK(!ring_heard(&capture.ring, 0));
}

static void the_last_bin_is_kept_at_the_end(void)
{
    memory_files_reset();
    RingCapture capture;
    ring_capture_begin(&capture, 11, SONG_MS, 94000, 0);
    play(&capture, 94000, 95900, LOUD);
    CHECK(!ring_heard(&capture.ring, 95));
    ring_capture_end(&capture, 1000);
    Ring saved;
    CHECK(ring_load(11, &saved));
    CHECK(ring_heard(&saved, 95));
}

static void colliding_keys_keep_their_own_rings(void)
{
    memory_files_reset();
    Ring first = {.key = 3};
    Ring second = {.key = 3 + RING_SLOTS};
    first.bins[0] = 10;
    second.bins[0] = 20;
    CHECK(ring_save(&first));
    CHECK(ring_save(&second));
    Ring back;
    CHECK(ring_load(3, &back));
    CHECK_EQUAL(10, back.bins[0]);
    CHECK(ring_load(3 + RING_SLOTS, &back));
    CHECK_EQUAL(20, back.bins[0]);
    CHECK(!ring_load(4, &back));
}

int main(void)
{
    static const CheckCase cases[] = {
        a_record_survives_encoding,          louder_audio_draws_longer_bars,
        listening_fills_the_bins_it_heard,   skipped_parts_stay_unheard,
        a_part_heard_briefly_is_not_kept,    the_last_bin_is_kept_at_the_end,
        colliding_keys_keep_their_own_rings,
    };
    int result = check_run(cases, (int)(sizeof cases / sizeof cases[0]));
    memory_files_reset();
    return result;
}
