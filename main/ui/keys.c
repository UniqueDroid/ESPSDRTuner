/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "keys.h"

key_event_t keys_update(bool left, bool right, uint32_t now_ms) {
    static bool was_left, was_right;
    static bool done;    /* this press has had its effect, wait for the release */
    static bool waiting; /* one short press on the right, maybe a second follows */
    static uint32_t since, released;
    key_event_t event = KEY_NONE;

    if ((left && !was_left) || (right && !was_right)) since = now_ms;
    if (left && right) {
        if (!done) event = KEY_BOTH;
        done = true;
        waiting = false;
    } else if ((left || right) && !done && now_ms - since >= KEY_LONG_MS) {
        event = left ? KEY_LEFT_LONG : KEY_RIGHT_LONG;
        done = true;
        waiting = false;
    } else if (!left && !right) {
        if (was_left && !done) event = KEY_LEFT;
        if (was_right && !done) {
            if (waiting) event = KEY_RIGHT_TWICE;
            waiting = !waiting;
            released = now_ms;
        }
        done = false;
        if (waiting && now_ms - released >= KEY_TWICE_MS) {
            event = KEY_RIGHT;
            waiting = false;
        }
    }
    was_left = left;
    was_right = right;
    return event;
}
