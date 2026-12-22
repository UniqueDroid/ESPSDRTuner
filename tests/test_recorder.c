/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host test: cc -Wall -Werror -Imain/dsp -Imain/rec tests/test_recorder.c main/rec/recorder.c */
#include "recorder.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIZE (32 * RECORDER_SECTOR)
static uint8_t memory[SIZE];
static int writes_left = -1; /* -1: unlimited */

static bool flash_read(uint32_t offset, void *data, size_t length) {
    assert(offset + length <= SIZE);
    memcpy(data, memory + offset, length);
    return true;
}
/* Like real flash: a write only clears bits, so unerased space shows up. */
static bool flash_write(uint32_t offset, const void *data, size_t length) {
    assert(offset + length <= SIZE);
    if (!writes_left) return false;
    if (writes_left > 0) writes_left--;
    for (size_t k = 0; k < length; k++) memory[offset + k] &= ((const uint8_t *)data)[k];
    return true;
}
static bool flash_erase(uint32_t offset) {
    assert(offset % RECORDER_SECTOR == 0 && offset < SIZE);
    memset(memory + offset, 0xff, RECORDER_SECTOR);
    return true;
}
static const recorder_flash_t flash = {SIZE, flash_read, flash_write, flash_erase};

static uint8_t bins[SPECTRUM_BINS];
static recording_t list[RECORDER_MAX], running;
static uint32_t room;

static unsigned record(unsigned frames, unsigned seed) {
    unsigned k = 0;
    for (; k < frames; k++) {
        memset(bins, (int)(seed + k), sizeof(bins));
        if (!recorder_add(2437, seed & 1, 5000 + k * 50, bins)) break;
    }
    return k;
}
static void verify(const recording_t *r, unsigned frames, unsigned seed) {
    recorder_frame_t frame;
    assert(r->frames == frames && r->ms == (frames - 1) * 50);
    for (unsigned k = 0; k < frames; k++) {
        assert(recorder_read(r, k, &frame, 1));
        assert(frame.ms == k * 50 && frame.centre_mhz == (2437 | (seed & 1 ? RECORDER_DEMO : 0)));
        assert(frame.bins[0] == (uint8_t)(seed + k) && frame.bins[255] == (uint8_t)(seed + k));
    }
    assert(!recorder_read(r, frames, &frame, 1));
}

int main(void) {
    for (unsigned k = 0; k < SIZE; k++) memory[k] = (uint8_t)rand(); /* never erased */
    assert(recorder_init(&flash));
    assert(recorder_list(list) == 0 && recorder_room() == (SIZE - RECORDER_SECTOR) / 264);

    assert(recorder_start(1700000000123ull) && !recorder_start(0));
    assert(record(100, 1) == 100);
    assert(recorder_running(&running, &room) && running.frames == 100 && !recorder_delete(running.id));
    recorder_stop();
    assert(recorder_start(0) && record(40, 2) == 40);
    recorder_stop();
    assert(recorder_start(0)); /* stopped before the first spectrum: leaves nothing */
    recorder_stop();
    assert(recorder_list(list) == 2);

    /* After a restart. */
    assert(recorder_init(&flash) && recorder_list(list) == 2);
    assert(list[0].started == 1700000000123ull);
    verify(&list[0], 100, 1);
    verify(&list[1], 40, 2);

    /* Power loss: everything but the last spectrum is kept. */
    assert(recorder_start(7) && record(55, 3) == 55);
    assert(recorder_init(&flash) && recorder_list(list) == 3);
    verify(&list[2], 54, 3);

    /* The space of a deleted recording is used again, its neighbours survive. */
    assert(recorder_delete(list[1].id) && !recorder_delete(999));
    assert(recorder_start(0));
    unsigned fitted = record(100000, 4), before = recorder_list(list);
    assert(before == 3 && fitted > 200 && list[2].frames == fitted); /* ended by itself when full */
    verify(&list[0], 100, 1);
    verify(&list[1], 54, 3);
    verify(&list[2], fitted, 4);
    assert(recorder_start(0)); /* only the gap of the deleted one is left */
    fitted = record(100000, 6);
    assert(recorder_list(list) == 4 && recorder_room() == 0 && !recorder_start(0));
    verify(&list[1], 54, 3);
    verify(&list[3], fitted, 6);
    assert(recorder_init(&flash) && recorder_list(list) == 4);

    /* A failing write ends the recording and keeps what is there. */
    for (int k = 0; k < 4; k++) assert(recorder_delete(list[k].id));
    assert(recorder_init(&flash) && recorder_list(list) == 0);
    assert(recorder_start(0) && record(10, 8) == 10);
    writes_left = 0;
    assert(record(1, 18) == 0);
    writes_left = -1;
    assert(recorder_init(&flash) && recorder_list(list) == 1);
    verify(&list[0], 9, 8);

    /* The list is limited. */
    assert(recorder_delete(list[0].id));
    for (unsigned k = 0; k < RECORDER_MAX; k++) {
        assert(recorder_start(0) && record(2, 2 * k) == 2);
        recorder_stop();
        assert(recorder_list(list) == k + 1 || k == 15);
        if (recorder_room() == 0) break;
    }
    assert(recorder_init(&flash));
    puts("recorder: ok");
}
