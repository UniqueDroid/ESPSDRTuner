/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "recorder.h"
#include <string.h>

#define MAGIC   0x31434552u /* "REC1" */
#define UNSET   0xffffffffu
#define SECTOR  RECORDER_SECTOR
#define FRAME   ((uint32_t)sizeof(recorder_frame_t))

/* First bytes of a header sector. Flash bits can be cleared without erasing,
 * so frames and deleted are written later, over their erased value. */
typedef struct {
    uint32_t magic, id;
    uint64_t started;
    uint32_t check;
    uint32_t frames, deleted;
    uint32_t reserved;
} header_t;

static const recorder_flash_t *flash;
static recording_t list[RECORDER_MAX]; /* sorted by offset */
static unsigned count;
static uint32_t next_id;

static bool active;
static recording_t now;
static uint32_t end, erased, start_ms; /* erased: first offset not erased yet */

static uint32_t check(const header_t *h) {
    uint32_t sum = 2166136261u;
    const uint8_t *bytes = (const uint8_t *)h;
    for (unsigned k = 0; k < offsetof(header_t, check); k++) sum = (sum ^ bytes[k]) * 16777619u;
    return sum;
}
static uint32_t frame_offset(const recording_t *r, uint32_t frame) {
    return r->offset + SECTOR + frame * FRAME;
}
static uint32_t round_up(uint32_t offset) {
    return (offset + SECTOR - 1) / SECTOR * SECTOR;
}
static uint32_t end_of(const recording_t *r) {
    return round_up(frame_offset(r, r->frames));
}
static bool set_word(const recording_t *r, size_t field, uint32_t value) {
    return flash->write(r->offset + field, &value, sizeof(value));
}
static bool frame_head(const recording_t *r, uint32_t frame, uint16_t *id, uint32_t *ms) {
    uint8_t head[offsetof(recorder_frame_t, bins)];
    if (frame_offset(r, frame) + FRAME > flash->size || !flash->read(frame_offset(r, frame), head, sizeof(head)))
        return false;
    memcpy(id, head, sizeof(*id));
    memcpy(ms, head + offsetof(recorder_frame_t, ms), sizeof(*ms));
    return true;
}

static void insert(const recording_t *r) {
    unsigned k = count++;
    for (; k && list[k - 1].offset > r->offset; k--) list[k] = list[k - 1];
    list[k] = *r;
}

/* The power failed during this recording. The last frame may be incomplete. */
static uint32_t count_frames(const recording_t *r) {
    uint32_t frames = 0, last = 0, ms;
    uint16_t id;
    while (frame_head(r, frames, &id, &ms) && id == (uint16_t)r->id && ms != UNSET && ms >= last) {
        last = ms;
        frames++;
    }
    return frames ? frames - 1 : 0;
}

bool recorder_init(const recorder_flash_t *f) {
    flash = f;
    count = 0;
    next_id = 1;
    active = false;
    for (uint32_t offset = 0; offset + 2 * SECTOR <= flash->size;) {
        header_t h;
        if (!flash->read(offset, &h, sizeof(h))) return false;
        if (h.magic != MAGIC || h.check != check(&h)) {
            offset += SECTOR;
            continue;
        }
        if (h.id >= next_id) next_id = h.id + 1;
        recording_t r = {.id = h.id, .offset = offset, .frames = h.frames, .started = h.started};
        if (h.deleted != UNSET || count == RECORDER_MAX) {
            offset += SECTOR;
            continue;
        }
        if (r.frames == UNSET) {
            r.frames = count_frames(&r);
            if (!set_word(&r, offsetof(header_t, frames), r.frames)) return false;
        }
        uint16_t id;
        if (!r.frames || r.frames > (flash->size - offset - SECTOR) / FRAME ||
            !frame_head(&r, r.frames - 1, &id, &r.ms)) {
            if (!set_word(&r, offsetof(header_t, deleted), 0)) return false;
            offset += SECTOR;
            continue;
        }
        insert(&r);
        offset = end_of(&r);
    }
    return true;
}

static uint32_t largest_gap(uint32_t *from) {
    uint32_t best = 0, at = 0;
    for (unsigned k = 0; k <= count; k++) {
        uint32_t to = k < count ? list[k].offset : flash->size / SECTOR * SECTOR;
        if (to > at && to - at > best) {
            best = to - at;
            *from = at;
        }
        if (k < count) at = end_of(&list[k]);
    }
    return best;
}

bool recorder_start(uint64_t started) {
    uint32_t from = 0, gap = flash ? largest_gap(&from) : 0;
    if (active || count == RECORDER_MAX || gap < 2 * SECTOR) return false;
    now = (recording_t){.id = next_id, .offset = from, .started = started};
    end = from + gap;
    header_t h = {.magic = MAGIC, .id = now.id, .started = started, .frames = UNSET, .deleted = UNSET, .reserved = UNSET};
    h.check = check(&h);
    /* The first data sector goes first: a header must never precede old frames. */
    if (!flash->erase(from + SECTOR) || !flash->erase(from) || !flash->write(from, &h, sizeof(h))) return false;
    erased = from + 2 * SECTOR;
    next_id++;
    return active = true;
}

bool recorder_add(unsigned centre_mhz, bool demo, uint32_t now_ms, const uint8_t bins[SPECTRUM_BINS]) {
    if (!active) return false;
    if (!now.frames) start_ms = now_ms;
    recorder_frame_t frame = {
        .id = (uint16_t)now.id,
        .centre_mhz = (uint16_t)(centre_mhz | (demo ? RECORDER_DEMO : 0)),
        .ms = now_ms - start_ms,
    };
    memcpy(frame.bins, bins, sizeof(frame.bins));
    uint32_t offset = frame_offset(&now, now.frames);
    bool fits = offset + FRAME <= end;
    if (fits && offset + FRAME > erased) {
        fits = flash->erase(erased);
        erased += SECTOR;
    }
    if (!fits || !flash->write(offset, &frame, sizeof(frame))) {
        recorder_stop();
        return false;
    }
    now.frames++;
    now.ms = frame.ms;
    return true;
}

void recorder_stop(void) {
    if (!active) return;
    active = false;
    if (now.frames && set_word(&now, offsetof(header_t, frames), now.frames))
        insert(&now);
    else
        set_word(&now, offsetof(header_t, deleted), 0);
}

bool recorder_delete(uint32_t id) {
    for (unsigned k = 0; k < count; k++) {
        if (list[k].id != id) continue;
        /* The running recording relies on the gap it started in, which only grows. */
        if (!set_word(&list[k], offsetof(header_t, deleted), 0)) return false;
        count--;
        memmove(&list[k], &list[k + 1], (count - k) * sizeof(*list));
        return true;
    }
    return false;
}

unsigned recorder_list(recording_t out[RECORDER_MAX]) {
    for (unsigned k = 0; k < count; k++) {
        unsigned j = k;
        for (; j && out[j - 1].id > list[k].id; j--) out[j] = out[j - 1];
        out[j] = list[k];
    }
    return count;
}

bool recorder_running(recording_t *out, uint32_t *room) {
    if (!active) return false;
    *out = now;
    *room = (end - frame_offset(&now, now.frames)) / FRAME;
    return true;
}

uint32_t recorder_room(void) {
    uint32_t from, gap = flash ? largest_gap(&from) : 0;
    return count == RECORDER_MAX || gap < 2 * SECTOR ? 0 : (gap - SECTOR) / FRAME;
}

bool recorder_read(const recording_t *r, uint32_t first, recorder_frame_t *out, unsigned n) {
    return first <= r->frames && n <= r->frames - first && flash->read(frame_offset(r, first), out, n * FRAME);
}
