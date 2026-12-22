/* SPDX-License-Identifier: GPL-3.0-or-later
 * Display and controls: T-Display S3 (esp32s3) or CYD (esp32). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

extern const int board_width, board_height;
extern const bool board_has_touch;

bool board_init(void);
/* Memory for pixels that board_push() can send, or NULL. */
uint16_t *board_alloc(int rows);
/* Send full rows and wait until they are out. Swaps the bytes of the pixels. */
void board_push(int y, int height, uint16_t *pixels);
void board_light(bool on);
/* The CYD has only the left one, its Boot button. */
void board_buttons(bool *left, bool *right);
bool board_touch(int *x, int *y);
