/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "gfx.h"
#include <stddef.h>

void gfx_fill(const canvas_t *c, int x, int y, int width, int height, uint16_t colour) {
    int right = x + width, bottom = y + height;
    if (x < 0) x = 0;
    if (right > c->width) right = c->width;
    if (y < c->top) y = c->top;
    if (bottom > c->bottom) bottom = c->bottom;
    for (; y < bottom; y++) {
        uint16_t *row = c->pixels + (y - c->top) * c->width;
        for (int k = x; k < right; k++) row[k] = colour;
    }
}

void gfx_frame(const canvas_t *c, int x, int y, int width, int height, uint16_t colour) {
    gfx_fill(c, x, y, width, 1, colour);
    gfx_fill(c, x, y + height - 1, width, 1, colour);
    gfx_fill(c, x, y, 1, height, colour);
    gfx_fill(c, x + width - 1, y, 1, height, colour);
}

static unsigned next_code(const char **text) {
    const uint8_t *s = (const uint8_t *)*text;
    unsigned code = *s++, more = code >= 0xe0 ? 2 : code >= 0xc0 ? 1 : 0;
    if (more) code &= more == 2 ? 0x0f : 0x1f;
    for (; more && *s; more--) code = code << 6 | (*s++ & 0x3f);
    *text = (const char *)s;
    return code;
}

static const glyph_t *find(const font_t *font, unsigned code) {
    int low = 0, high = font->count - 1;
    while (low <= high) {
        int middle = (low + high) / 2;
        if (font->glyphs[middle].code == code) return &font->glyphs[middle];
        if (font->glyphs[middle].code < code) low = middle + 1;
        else high = middle - 1;
    }
    return NULL;
}

int gfx_text_width(const font_t *font, const char *text) {
    int width = 0;
    while (*text) {
        const glyph_t *g = find(font, next_code(&text));
        if (g) width += g->advance;
    }
    return width;
}

static uint16_t mix(uint16_t back, uint16_t front, unsigned cover) { /* cover 0..15 */
    if (cover == 15) return front;
    unsigned r = (back >> 11) * (15 - cover) + (front >> 11) * cover;
    unsigned g = (back >> 5 & 63) * (15 - cover) + (front >> 5 & 63) * cover;
    unsigned b = (back & 31) * (15 - cover) + (front & 31) * cover;
    return (uint16_t)((r + 7) / 15 << 11 | (g + 7) / 15 << 5 | (b + 7) / 15);
}

void gfx_text(const canvas_t *c, const font_t *font, int x, int middle, align_t align, uint16_t colour,
              const char *text) {
    const int baseline = middle + (font->digit_height + 1) / 2;
    if (align != LEFT) x -= gfx_text_width(font, text) / (align == CENTRE ? 2 : 1);
    while (*text) {
        const glyph_t *g = find(font, next_code(&text));
        if (!g) continue;
        const int stride = (g->width + 1) / 2;
        for (int k = 0; k < g->height; k++) {
            const int y = baseline + g->y + k;
            if (y < c->top || y >= c->bottom) continue;
            const uint8_t *from = font->pixels + g->offset + k * stride;
            uint16_t *row = c->pixels + (y - c->top) * c->width;
            for (int j = 0; j < g->width; j++) {
                const int at = x + g->x + j;
                const unsigned cover = j & 1 ? from[j / 2] & 15 : from[j / 2] >> 4;
                if (cover && at >= 0 && at < c->width) row[at] = mix(row[at], colour, cover);
            }
        }
        x += g->advance;
    }
}
