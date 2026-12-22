/* SPDX-License-Identifier: GPL-3.0-or-later
 * Turns two buttons into presses. Call it every 10 to 40 ms. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { KEY_NONE, KEY_LEFT, KEY_LEFT_LONG, KEY_RIGHT, KEY_RIGHT_TWICE, KEY_RIGHT_LONG, KEY_BOTH } key_event_t;
#define KEY_LONG_MS  550u
#define KEY_TWICE_MS 260u

key_event_t keys_update(bool left, bool right, uint32_t now_ms);
