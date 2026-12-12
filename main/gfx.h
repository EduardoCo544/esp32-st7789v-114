#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} rgb888_t;

typedef struct {
    uint16_t *fb;   /* Framebuffer RGB565 en orden big-endian para ST7789V */
    int width;
    int height;
} gfx_canvas_t;

static inline uint16_t gfx_rgb565_be(uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t c = ((uint16_t)(r & 0xF8) << 8) |
                 ((uint16_t)(g & 0xFC) << 3) |
                 ((uint16_t)(b >> 3));
    return (uint16_t)((c >> 8) | (c << 8));
}

static inline rgb888_t gfx_lerp_color(rgb888_t a, rgb888_t b, uint8_t t)
{
    rgb888_t out;
    out.r = (uint8_t)(a.r + (((int)b.r - (int)a.r) * t) / 255);
    out.g = (uint8_t)(a.g + (((int)b.g - (int)a.g) * t) / 255);
    out.b = (uint8_t)(a.b + (((int)b.b - (int)a.b) * t) / 255);
    return out;
}

void gfx_fill_vgradient(gfx_canvas_t *cv, rgb888_t top, rgb888_t bottom);
void gfx_blend_pixel(gfx_canvas_t *cv, int x, int y, rgb888_t color, uint8_t alpha);
void gfx_fill_rect_alpha(gfx_canvas_t *cv, int x, int y, int w, int h, rgb888_t color, uint8_t alpha);
void gfx_fill_round_rect_alpha(gfx_canvas_t *cv, int x, int y, int w, int h, int radius, rgb888_t color, uint8_t alpha);
void gfx_fill_circle_alpha(gfx_canvas_t *cv, int cx, int cy, int r, rgb888_t color, uint8_t alpha);
void gfx_draw_text_utf8(gfx_canvas_t *cv, int x, int y, const char *text, int scale,
                        rgb888_t color, uint8_t alpha, bool bold);
