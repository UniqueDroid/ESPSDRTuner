/* SPDX-License-Identifier: GPL-3.0-or-later
 * Waterfall recordings in a flash partition. They survive a restart, and a
 * recording cut off by a power loss is repaired by recorder_init().
 * Not thread-safe: the caller serialises all calls. */
#pragma once
#include "spectrum.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RECORDER_SECTOR 4096u
#define RECORDER_MAX    16u

/* Flash access. Offsets count from the start of the partition. */
typedef struct {
    uint32_t size;
    bool (*read)(uint32_t offset, void *data, size_t length);
    bool (*write)(uint32_t offset, const void *data, size_t length);
    bool (*erase)(uint32_t offset); /* one sector */
} recorder_flash_t;

/* One spectrum as stored and as sent to the browser, little-endian. */
#define RECORDER_DEMO 0x8000u /* flag in centre_mhz: simulated */
typedef struct {
    uint16_t id, centre_mhz;
    uint32_t ms; /* since the start of the recording */
    uint8_t bins[SPECTRUM_BINS];
} recorder_frame_t;
_Static_assert(sizeof(recorder_frame_t) == 264, "stored format");

typedef struct {
    uint32_t id, offset; /* offset of the header sector, the frames follow it */
    uint32_t frames, ms;
    uint64_t started; /* Unix time in ms from the browser, 0 if unknown */
} recording_t;

bool recorder_init(const recorder_flash_t *flash);
/* Start in the largest free gap. Fails if one is running or there is no room. */
bool recorder_start(uint64_t started);
/* False once the recording has ended because the space or the flash gave out. */
bool recorder_add(unsigned centre_mhz, bool demo, uint32_t now_ms, const uint8_t bins[SPECTRUM_BINS]);
void recorder_stop(void);
bool recorder_delete(uint32_t id); /* not the running one */
/* Finished recordings, oldest first. */
unsigned recorder_list(recording_t out[RECORDER_MAX]);
/* The running recording, or false. room = frames that still fit into it. */
bool recorder_running(recording_t *out, uint32_t *room);
/* Frames that the next recording could hold. */
uint32_t recorder_room(void);
/* Read frames of a finished recording. */
bool recorder_read(const recording_t *recording, uint32_t first, recorder_frame_t *out, unsigned n);
