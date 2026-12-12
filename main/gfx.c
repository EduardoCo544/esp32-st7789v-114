#include "gfx.h"
#include "font5x7.h"

static inline void unpack_rgb565_be(uint16_t be, uint8_t *r, uint8_t *g, uint8_t *b)
{
    uint16_t c = (uint16_t)((be >> 8) | (be << 8));
    *r = (uint8_t)((c >> 8) & 0xF8);
    *g = (uint8_t)((c >> 3) & 0xFC);
    *b = (uint8_t)((c << 3) & 0xF8);
}

void gfx_fill_vgradient(gfx_canvas_t *cv, rgb888_t top, rgb888_t bottom)
{
    for (int y = 0; y < cv->height; y++) {
        uint8_t t = (uint8_t)((y * 255) / (cv->height - 1));
        rgb888_t c = gfx_lerp_color(top, bottom, t);
        uint16_t px = gfx_rgb565_be(c.r, c.g, c.b);
        uint16_t *row = &cv->fb[y * cv->width];
        for (int x = 0; x < cv->width; x++) {
            row[x] = px;
        }
    }
}

void gfx_blend_pixel(gfx_canvas_t *cv, int x, int y, rgb888_t color, uint8_t alpha)
{
    if (x < 0 || x >= cv->width || y < 0 || y >= cv->height || alpha == 0) {
        return;
    }
    int idx = y * cv->width + x;
    if (alpha == 255) {
        cv->fb[idx] = gfx_rgb565_be(color.r, color.g, color.b);
        return;
    }

    uint8_t br, bg, bb;
    unpack_rgb565_be(cv->fb[idx], &br, &bg, &bb);
    uint8_t inv = (uint8_t)(255 - alpha);
    uint8_t r = (uint8_t)(((int)color.r * alpha + (int)br * inv) >> 8);
    uint8_t g = (uint8_t)(((int)color.g * alpha + (int)bg * inv) >> 8);
    uint8_t b = (uint8_t)(((int)color.b * alpha + (int)bb * inv) >> 8);
    cv->fb[idx] = gfx_rgb565_be(r, g, b);
}

void gfx_fill_rect_alpha(gfx_canvas_t *cv, int x, int y, int w, int h, rgb888_t color, uint8_t alpha)
{
    if (w <= 0 || h <= 0 || alpha == 0) {
        return;
    }
    int x0 = (x < 0) ? 0 : x;
    int y0 = (y < 0) ? 0 : y;
    int x1 = (x + w > cv->width) ? cv->width : (x + w);
    int y1 = (y + h > cv->height) ? cv->height : (y + h);

    if (alpha == 255) {
        uint16_t px = gfx_rgb565_be(color.r, color.g, color.b);
        for (int py = y0; py < y1; py++) {
            uint16_t *row = &cv->fb[py * cv->width];
            for (int px_i = x0; px_i < x1; px_i++) {
                row[px_i] = px;
            }
        }
        return;
    }

    for (int py = y0; py < y1; py++) {
        for (int px_i = x0; px_i < x1; px_i++) {
            gfx_blend_pixel(cv, px_i, py, color, alpha);
        }
    }
}

void gfx_fill_round_rect_alpha(gfx_canvas_t *cv, int x, int y, int w, int h, int radius, rgb888_t color, uint8_t alpha)
{
    if (w <= 0 || h <= 0 || alpha == 0) {
        return;
    }
    if (radius * 2 > w) radius = w / 2;
    if (radius * 2 > h) radius = h / 2;
    if (radius <= 0) {
        gfx_fill_rect_alpha(cv, x, y, w, h, color, alpha);
        return;
    }

    for (int dy = 0; dy < h; dy++) {
        int inset = 0;
        if (dy < radius) {
            int cy = radius - dy;
            while ((radius - inset) * (radius - inset) + cy * cy > radius * radius && inset < radius) {
                inset++;
            }
        } else if (dy >= h - radius) {
            int cy = dy - (h - radius - 1);
            while ((radius - inset) * (radius - inset) + cy * cy > radius * radius && inset < radius) {
                inset++;
            }
        }
        gfx_fill_rect_alpha(cv, x + inset, y + dy, w - 2 * inset, 1, color, alpha);
    }
}

void gfx_fill_circle_alpha(gfx_canvas_t *cv, int cx, int cy, int r, rgb888_t color, uint8_t alpha)
{
    if (r <= 0 || alpha == 0) {
        return;
    }
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= r * r) {
                gfx_blend_pixel(cv, cx + dx, cy + dy, color, alpha);
            }
        }
    }
}

void gfx_draw_text_utf8(gfx_canvas_t *cv, int x, int y, const char *text, int scale,
                        rgb888_t color, uint8_t alpha, bool bold)
{
    if (!text || scale <= 0 || alpha == 0) {
        return;
    }

    int cursor_x = x;
    const char *p = text;
    uint32_t cp;
    uint8_t rows[FONT_GLYPH_H];

    while ((cp = font_utf8_next(&p)) != 0) {
        font_get_glyph(cp, rows);
        for (int r = 0; r < FONT_GLYPH_H; r++) {
            uint8_t bits = rows[r];
            if (bits == 0) {
                continue;
            }
            for (int c = 0; c < FONT_GLYPH_W; c++) {
                if (bits & (1U << (FONT_GLYPH_W - 1 - c))) {
                    int px = cursor_x + c * scale;
                    int py = y + r * scale;
                    gfx_fill_rect_alpha(cv, px, py, scale, scale, color, alpha);
                    if (bold) {
                        gfx_fill_rect_alpha(cv, px + 1, py, scale, scale, color, alpha);
                    }
                }
            }
        }
        cursor_x += FONT_ADVANCE_X * scale;
    }
}
