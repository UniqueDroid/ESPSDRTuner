/* SPDX-License-Identifier: GPL-3.0-or-later
 * Drawing into a part of the screen. All coordinates are screen coordinates,
 * everything outside the part is cut off. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))

typedef struct {
    uint16_t *pixels; /* RGB565, rows of width pixels */
    int width, top, bottom; /* rows top .. bottom - 1 of the screen */
} canvas_t;

typedef struct {
    uint16_t code, offset; /* Unicode, first byte in the pixels */
    uint8_t width, height;
    int8_t x, y; /* top left corner seen from the pen on the baseline */
    uint8_t advance;
} glyph_t;
typedef struct {
    const glyph_t *glyphs; /* sorted by code */
    const uint8_t *pixels; /* 4 bits each, the left one in the upper half */
    uint8_t count, digit_height;
} font_t;

extern const font_t font_text, font_bold, font_title, font_head, font_big, font_huge;
extern const uint8_t qr_size;
extern const uint32_t qr_rows[];

void gfx_fill(const canvas_t *c, int x, int y, int width, int height, uint16_t colour);
void gfx_frame(const canvas_t *c, int x, int y, int width, int height, uint16_t colour);

typedef enum { LEFT, CENTRE, RIGHT } align_t;
int gfx_text_width(const font_t *font, const char *text);
/* UTF-8 text. Digits and capitals are centred on the row middle. */
void gfx_text(const canvas_t *c, const font_t *font, int x, int middle, align_t align, uint16_t colour,
              const char *text);
