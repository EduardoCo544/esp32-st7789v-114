#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_idf_version.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "display_config.h"
#include "font5x7.h"
#include "gfx.h"
#include "lyrics_data.h"

static const char *TAG = "ig_lyrics";

#define LIVE_UART_NUM       UART_NUM_0
#define LIVE_RX_BUF_SIZE    2048
#define LIVE_LINE_MAX       320
#define LIVE_TEXT_MAX       128

/* Tabla seno 0..255 para animaciones suaves sin punto flotante */
static const uint8_t s_sin256[64] = {
    128,140,152,165,177,188,199,209,218,226,234,240,245,250,253,254,
    255,254,253,250,245,240,234,226,218,209,199,188,177,165,152,140,
    128,115,103, 90, 78, 67, 56, 46, 37, 29, 21, 15, 10,  5,  2,  1,
      0,  1,  2,  5, 10, 15, 21, 29, 37, 46, 56, 67, 78, 90,103,115,
};

static inline uint8_t fast_sin(uint32_t phase)
{
    return s_sin256[(phase >> 2) & 63];
}

typedef struct {
    rgb888_t bg_top;
    rgb888_t bg_bot;
    rgb888_t accent;
    const char *label;
} section_theme_t;

/* Paletas predefinidas para modo Live (una por cada cancion segun hash) */
static const section_theme_t s_live_palettes[] = {
    { {18, 12, 46}, {68, 14, 52}, {244, 63, 94},  "LIVE" }, /* Carmesi / Magenta */
    { {10, 24, 54}, {44, 14, 78}, {56, 189, 248}, "LIVE" }, /* Indigo / Cian */
    { {12, 34, 42}, {22, 16, 62}, {52, 211, 153}, "LIVE" }, /* Esmeralda / Noche */
    { {58, 16, 14}, {38, 12, 54}, {251, 146, 60}, "LIVE" }, /* Ambar / Vino */
    { {48, 10, 56}, {16, 20, 62}, {232, 121, 249},"LIVE" }, /* Purpura / Neon */
    { {64, 12, 32}, {28, 16, 68}, {250, 204, 21}, "LIVE" }, /* Rubi / Dorado */
};

/* Estado compartido entre UART RX (modo Live desde PC) y el loop de render */
typedef struct {
    bool active;
    bool playing;
    char title[64];
    char artist[64];
    uint32_t duration_ms;
    uint32_t pos_ms;
    int64_t pos_update_us;
    char prev_line[LIVE_TEXT_MAX];
    char curr_line[LIVE_TEXT_MAX];
    char next_line[LIVE_TEXT_MAX];
    int active_word_idx;      /* >= 0: palabra activa; -1: linea entera; -2: instrumental */
    int64_t line_change_us;
    int64_t word_change_us;
    uint8_t palette_idx;
} live_state_t;

static live_state_t s_live = {0};
static SemaphoreHandle_t s_live_mutex = NULL;

static uint8_t hash_palette(const char *a, const char *b)
{
    uint32_t h = 5381;
    for (const char *p = a; p && *p; p++) h = ((h << 5) + h) ^ (uint8_t)(*p);
    for (const char *p = b; p && *p; p++) h = ((h << 5) + h) ^ (uint8_t)(*p);
    return (uint8_t)(h % (sizeof(s_live_palettes) / sizeof(s_live_palettes[0])));
}

/*
 * Protocolo serial simple (UTF-8, 115200 8N1, terminado en '\n'):
 *   @M|<titulo>|<artista>|<duracion_ms>|<playing 0|1>
 *   @L|<frase_anterior>|<frase_actual>|<frase_siguiente>|<idx_palabra>
 *   @T|<pos_ms>|<playing 0|1>
 *   @DEMO
 */
static char *next_field(char **cursor)
{
    char *start = *cursor;
    if (!start) {
        return "";
    }
    char *sep = strchr(start, '|');
    if (sep) {
        *sep = '\0';
        *cursor = sep + 1;
    } else {
        *cursor = NULL;
    }
    return start;
}

static void process_serial_line(char *line)
{
    if (line[0] != '@') {
        return;
    }

    int64_t now_us = esp_timer_get_time();

    if (strcmp(line, "@DEMO") == 0) {
        if (xSemaphoreTake(s_live_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            s_live.active = false;
            xSemaphoreGive(s_live_mutex);
        }
        return;
    }

    char *p = line + 1;
    char *cmd = next_field(&p);

    if (xSemaphoreTake(s_live_mutex, pdMS_TO_TICKS(50)) != pdTRUE) {
        return;
    }

    if (strcmp(cmd, "M") == 0) {
        const char *title  = next_field(&p);
        const char *artist = next_field(&p);
        const char *dur_s  = next_field(&p);
        const char *play_s = next_field(&p);

        snprintf(s_live.title, sizeof(s_live.title), "%s", title);
        snprintf(s_live.artist, sizeof(s_live.artist), "%s", artist);
        s_live.duration_ms = (uint32_t)strtoul(dur_s, NULL, 10);
        if (s_live.duration_ms < 1000) {
            s_live.duration_ms = 180000;
        }
        s_live.playing = (atoi(play_s) != 0);
        s_live.pos_update_us = now_us;
        s_live.palette_idx = hash_palette(s_live.title, s_live.artist);
        s_live.active = true;
    } else if (strcmp(cmd, "L") == 0) {
        const char *prev_l = next_field(&p);
        const char *curr_l = next_field(&p);
        const char *next_l = next_field(&p);
        const char *widx_s = next_field(&p);

        bool line_changed = (strcmp(s_live.curr_line, curr_l) != 0);
        int new_widx = atoi(widx_s);
        bool word_changed = line_changed || (new_widx != s_live.active_word_idx);

        snprintf(s_live.prev_line, sizeof(s_live.prev_line), "%s", prev_l);
        snprintf(s_live.curr_line, sizeof(s_live.curr_line), "%s", curr_l);
        snprintf(s_live.next_line, sizeof(s_live.next_line), "%s", next_l);
        s_live.active_word_idx = new_widx;

        if (line_changed) {
            s_live.line_change_us = now_us;
        }
        if (word_changed) {
            s_live.word_change_us = now_us;
        }
        s_live.active = true;
    } else if (strcmp(cmd, "T") == 0) {
        const char *pos_s  = next_field(&p);
        const char *play_s = next_field(&p);

        s_live.pos_ms = (uint32_t)strtoul(pos_s, NULL, 10);
        s_live.playing = (atoi(play_s) != 0);
        s_live.pos_update_us = now_us;
        s_live.active = true;
    }

    xSemaphoreGive(s_live_mutex);
}

static void serial_rx_task(void *arg)
{
    uint8_t chunk[64];
    char line_buf[LIVE_LINE_MAX];
    size_t line_len = 0;

    while (1) {
        int n = uart_read_bytes(LIVE_UART_NUM, chunk, sizeof(chunk), pdMS_TO_TICKS(50));
        for (int i = 0; i < n; i++) {
            char c = (char)chunk[i];
            if (c == '\r') {
                continue;
            }
            if (c == '\n') {
                if (line_len > 0) {
                    line_buf[line_len] = '\0';
                    process_serial_line(line_buf);
                    line_len = 0;
                }
            } else if (line_len + 1 < sizeof(line_buf)) {
                line_buf[line_len++] = c;
            } else {
                line_len = 0; /* Descartar linea corrupta demasiado larga */
            }
        }
    }
}

static section_theme_t get_demo_theme(lyric_section_t sec)
{
    switch (sec) {
    case SEC_INTRO:
        return (section_theme_t){ {16, 14, 42}, {44, 14, 56}, {244, 63, 94},  "INTRO" };
    case SEC_VERSO_1:
        return (section_theme_t){ {20, 11, 44}, {62, 16, 46}, {236, 72, 153}, "VERSO 1" };
    case SEC_CORO_1:
        return (section_theme_t){ {76, 8, 28},  {46, 12, 82}, {251, 113, 133},"CORO" };
    case SEC_INTERLUDIO:
        return (section_theme_t){ {12, 18, 44}, {40, 14, 58}, {168, 85, 247}, "INTERLUDIO" };
    case SEC_VERSO_2:
        return (section_theme_t){ {11, 22, 52}, {46, 16, 78}, {56, 189, 248}, "VERSO 2" };
    case SEC_CORO_2:
        return (section_theme_t){ {88, 10, 32}, {54, 12, 86}, {250, 204, 21}, "CORO" };
    case SEC_OUTRO:
    default:
        return (section_theme_t){ {52, 8, 28},  {12, 10, 24}, {244, 114, 182},"OUTRO" };
    }
}

static int find_active_word(uint32_t elapsed_ms)
{
    int idx = 0;
    for (int i = 0; i < (int)SONG_LYRICS_COUNT; i++) {
        if (SONG_LYRICS[i].time_ms <= elapsed_ms) {
            idx = i;
        } else {
            break;
        }
    }
    return idx;
}

static void get_phrase_bounds(int idx, int *out_first, int *out_last)
{
    uint8_t pid = SONG_LYRICS[idx].phrase_id;
    int f = idx;
    int l = idx;
    while (f > 0 && SONG_LYRICS[f - 1].phrase_id == pid) {
        f--;
    }
    while (l + 1 < (int)SONG_LYRICS_COUNT && SONG_LYRICS[l + 1].phrase_id == pid) {
        l++;
    }
    *out_first = f;
    *out_last = l;
}

static void build_phrase_text(int first, int last, char *buf, size_t buf_sz)
{
    buf[0] = '\0';
    size_t pos = 0;
    for (int i = first; i <= last; i++) {
        if (!SONG_LYRICS[i].word) {
            continue;
        }
        int written = snprintf(buf + pos, buf_sz - pos, "%s%s",
                               (pos > 0) ? " " : "", SONG_LYRICS[i].word);
        if (written < 0 || pos + (size_t)written >= buf_sz) {
            break;
        }
        pos += (size_t)written;
    }
}

/* Recorta una cadena UTF-8 para que no exceda max_w px a escala 1 */
static void truncate_to_width(const char *src, char *dst, size_t dst_sz, int max_w)
{
    if (!src || dst_sz == 0) {
        return;
    }
    if (font_measure_utf8(src, 1) <= max_w) {
        snprintf(dst, dst_sz, "%s", src);
        return;
    }
    const char *p = src;
    size_t out_i = 0;
    int width = 0;
    int limit = max_w - font_measure_utf8("...", 1);
    while (*p != '\0') {
        const char *prev = p;
        uint32_t cp = font_utf8_next(&p);
        if (cp == 0) break;
        size_t clen = (size_t)(p - prev);
        if (width + FONT_ADVANCE_X > limit || out_i + clen + 4 >= dst_sz) {
            break;
        }
        memcpy(dst + out_i, prev, clen);
        out_i += clen;
        width += FONT_ADVANCE_X;
    }
    memcpy(dst + out_i, "...", 4);
}

/* Barra superior horizontal (240 px de ancho) + reloj + titulo + seccion */
static void draw_story_header(gfx_canvas_t *cv, uint32_t elapsed_ms, uint32_t total_ms,
                              const char *title, section_theme_t theme, bool show_title)
{
    const int bar_x = 10;
    const int bar_y = 6;
    const int bar_w = cv->width - 20;
    const int bar_h = 3;

    gfx_fill_round_rect_alpha(cv, bar_x, bar_y, bar_w, bar_h, 1, (rgb888_t){255, 255, 255}, 65);

    if (total_ms == 0) total_ms = 1;
    uint32_t clamped = (elapsed_ms > total_ms) ? total_ms : elapsed_ms;
    int fill_w = (int)((uint64_t)bar_w * clamped / total_ms);
    if (fill_w > 0) {
        gfx_fill_round_rect_alpha(cv, bar_x, bar_y, fill_w, bar_h, 1, (rgb888_t){255, 255, 255}, 240);
    }

    char time_buf[12];
    uint32_t secs = clamped / 1000;
    snprintf(time_buf, sizeof(time_buf), "%02lu:%02lu",
             (unsigned long)(secs / 60), (unsigned long)(secs % 60));
    gfx_draw_text_utf8(cv, 10, 12, time_buf, 1, (rgb888_t){240, 240, 255}, 190, false);

    int lbl_w = font_measure_utf8(theme.label, 1);
    int pill_w = lbl_w + 10;
    int pill_x = cv->width - 10 - pill_w;
    gfx_fill_round_rect_alpha(cv, pill_x, 12, pill_w, 12, 5, theme.accent, 95);
    gfx_draw_text_utf8(cv, pill_x + 5, 12, theme.label, 1, (rgb888_t){255, 255, 255}, 235, false);

    if (show_title && title && title[0] != '\0') {
        int left_x = 46;
        int avail = pill_x - left_x - 6;
        if (avail > 24) {
            char short_title[40];
            truncate_to_width(title, short_title, sizeof(short_title), avail);
            int tw = font_measure_utf8(short_title, 1);
            int tx = left_x + (avail - tw) / 2;
            gfx_draw_text_utf8(cv, tx, 12, short_title, 1, (rgb888_t){230, 220, 245}, 125, false);
        }
    }
}

/* Ecualizador horizontal adaptado a 240x135 */
static void draw_visualizer(gfx_canvas_t *cv, uint32_t anim_ms, rgb888_t accent, bool big_mode, bool playing)
{
    const int num_bars = big_mode ? 17 : 25;
    const int bar_w = big_mode ? 7 : 5;
    const int gap = big_mode ? 4 : 3;
    const int total_w = num_bars * bar_w + (num_bars - 1) * gap;
    const int start_x = (cv->width - total_w) / 2;
    const int base_y = big_mode ? 104 : 131;
    const int max_h = big_mode ? 34 : 9;
    const int min_h = big_mode ? 5 : 2;

    for (int i = 0; i < num_bars; i++) {
        int h = min_h;
        if (playing) {
            uint32_t p1 = (anim_ms / 14) + (uint32_t)(i * 19);
            uint32_t p2 = (anim_ms / 23) + (uint32_t)(i * 37);
            uint32_t wave = ((uint32_t)fast_sin(p1) + (uint32_t)fast_sin(p2)) / 2;
            h = min_h + (int)((wave * (uint32_t)(max_h - min_h)) / 255);
        }
        int x = start_x + i * (bar_w + gap);
        int y = base_y - h;
        uint8_t alpha = big_mode ? 205 : 115;
        gfx_fill_round_rect_alpha(cv, x, y, bar_w, h, 2, accent, alpha);
    }
}

/* Motor unificado de renderizado de frase palabra por palabra (usado por Demo y Live) */
static void draw_phrase_words(gfx_canvas_t *cv,
                              const char *prev_txt,
                              const char *words[], int word_count,
                              int active_word,
                              const char *next_txt,
                              uint32_t phrase_age_ms,
                              uint32_t word_age_ms,
                              bool long_hold,
                              uint32_t anim_ms,
                              bool playing,
                              section_theme_t theme)
{
    /* 1. Frase anterior desvanecida arriba */
    if (prev_txt && prev_txt[0] != '\0') {
        char clipped[64];
        truncate_to_width(prev_txt, clipped, sizeof(clipped), cv->width - 12);
        int glide = (phrase_age_ms < 160) ? (int)(6 - (phrase_age_ms * 6) / 160) : 0;
        int pw = font_measure_utf8(clipped, 1);
        int px = (cv->width - pw) / 2;
        gfx_draw_text_utf8(cv, px, 29 + glide, clipped, 1, (rgb888_t){235, 225, 245}, 95, false);
    }

    if (word_count <= 0) {
        draw_visualizer(cv, anim_ms, theme.accent, false, playing);
        return;
    }

    /* 2. Elegir escala automatica (3x para frases muy cortas, 2x normal, 1x si es muy larga) */
    int scale = 2;
    if (word_count <= 2) {
        int total_3x = 0;
        for (int k = 0; k < word_count; k++) {
            total_3x += font_measure_utf8(words[k], 3) + ((k > 0) ? 11 : 0);
        }
        if (total_3x <= cv->width - 24) {
            scale = 3;
        }
    }

    typedef struct {
        int line;
        int x_in_line;
        int w;
    } word_pos_t;

    word_pos_t pos[24];
    int line_w[5] = {0};
    int num_lines = 1;
    if (word_count > 24) word_count = 24;

    /* Probar word-wrap a escala elegida; si supera 3 lineas, bajar a escala 1 */
    for (int attempt = 0; attempt < 2; attempt++) {
        memset(line_w, 0, sizeof(line_w));
        num_lines = 1;
        int space_w = (scale == 3) ? 11 : ((scale == 2) ? 7 : 4);
        int max_line_w = cv->width - 14;

        for (int k = 0; k < word_count; k++) {
            int w = font_measure_utf8(words[k], scale);
            int cur = num_lines - 1;
            if (line_w[cur] > 0 && line_w[cur] + space_w + w > max_line_w && num_lines < 5) {
                num_lines++;
                cur = num_lines - 1;
            }
            pos[k].line = cur;
            pos[k].x_in_line = (line_w[cur] > 0) ? (line_w[cur] + space_w) : 0;
            pos[k].w = w;
            line_w[cur] = pos[k].x_in_line + w;
        }

        if (scale == 2 && num_lines > 3) {
            scale = 1;
        } else {
            break;
        }
    }

    const int line_h = FONT_GLYPH_H * scale + ((scale == 1) ? 4 : 5);
    const int block_h = num_lines * line_h - ((scale == 1) ? 4 : 5);
    const int center_y = 75;
    const int start_y = center_y - block_h / 2;

    /* 3. Dibujar palabras hasta active_word (o todas si active_word < 0) */
    int limit_idx = (active_word < 0) ? (word_count - 1) : active_word;
    if (limit_idx >= word_count) limit_idx = word_count - 1;

    for (int k = 0; k <= limit_idx; k++) {
        int line_x0 = (cv->width - line_w[pos[k].line]) / 2;
        int wx = line_x0 + pos[k].x_in_line;
        int wy = start_y + pos[k].line * line_h;

        bool is_active = (active_word >= 0 && k == active_word);
        if (is_active) {
            int slide_y = 0;
            uint8_t txt_alpha = 255;
            if (word_age_ms < 100) {
                int inv = 100 - (int)word_age_ms;
                slide_y = (inv * inv * 6) / (100 * 100);
                txt_alpha = (uint8_t)(125 + (word_age_ms * 130) / 100);
            }

            uint8_t pill_alpha = 205;
            if (long_hold && playing) {
                uint8_t p = fast_sin(word_age_ms / 12);
                pill_alpha = (uint8_t)(160 + (p >> 2));
            }

            int pad_x = (scale == 3) ? 8 : ((scale == 2) ? 5 : 3);
            int pad_y = (scale == 3) ? 4 : ((scale == 2) ? 2 : 1);
            gfx_fill_round_rect_alpha(cv,
                                      wx - pad_x,
                                      wy + slide_y - pad_y + scale,
                                      pos[k].w + pad_x * 2,
                                      FONT_GLYPH_H * scale + pad_y * 2 - scale,
                                      (scale == 1) ? 3 : 6,
                                      theme.accent,
                                      pill_alpha);

            gfx_draw_text_utf8(cv, wx + 1, wy + slide_y + 1, words[k], scale,
                               (rgb888_t){0, 0, 0}, (uint8_t)(txt_alpha / 2), scale >= 2);
            gfx_draw_text_utf8(cv, wx, wy + slide_y, words[k], scale,
                               (rgb888_t){255, 255, 255}, txt_alpha, scale >= 2);
        } else {
            uint8_t alpha = (active_word < 0) ? 245 : 195;
            gfx_draw_text_utf8(cv, wx + 1, wy + 1, words[k], scale,
                               (rgb888_t){0, 0, 0}, 65, false);
            gfx_draw_text_utf8(cv, wx, wy, words[k], scale,
                               (rgb888_t){255, 255, 255}, alpha, false);
        }
    }

    /* 4. Vista previa tenue abajo si hay espacio */
    if (next_txt && next_txt[0] != '\0' && num_lines <= 2) {
        char clipped[64];
        truncate_to_width(next_txt, clipped, sizeof(clipped), cv->width - 12);
        int nw = font_measure_utf8(clipped, 1);
        int nx = (cv->width - nw) / 2;
        gfx_draw_text_utf8(cv, nx, 106, clipped, 1, (rgb888_t){210, 200, 230}, 75, false);
    }

    draw_visualizer(cv, anim_ms, theme.accent, false, playing);
}

/* Vista instrumental / Now Playing horizontal (Intro, Interludio o sin letra) */
static void draw_now_playing_view(gfx_canvas_t *cv, uint32_t anim_ms,
                                  const char *title, const char *subtitle,
                                  int32_t countdown_ms, bool playing, section_theme_t theme)
{
    uint8_t pulse = playing ? fast_sin(anim_ms / 18) : 64;
    gfx_fill_circle_alpha(cv, cv->width / 2, 74, 40 + (pulse >> 5), theme.accent, 26);

    /* Titulo (escala 2 si cabe, si no escala 1 negrita) */
    int t_scale = (font_measure_utf8(title, 2) <= cv->width - 16) ? 2 : 1;
    char t_buf[48];
    if (t_scale == 1) {
        truncate_to_width(title, t_buf, sizeof(t_buf), cv->width - 16);
    } else {
        snprintf(t_buf, sizeof(t_buf), "%s", title);
    }
    int tw = font_measure_utf8(t_buf, t_scale);
    int tx = (cv->width - tw) / 2;
    int ty = (t_scale == 2) ? 31 : 36;
    gfx_draw_text_utf8(cv, tx + 1, ty + 1, t_buf, t_scale, (rgb888_t){0, 0, 0}, 120, true);
    gfx_draw_text_utf8(cv, tx,     ty,     t_buf, t_scale, (rgb888_t){255, 255, 255}, 250, true);

    /* Subtitulo / Artista */
    if (subtitle && subtitle[0] != '\0') {
        char s_buf[48];
        truncate_to_width(subtitle, s_buf, sizeof(s_buf), cv->width - 20);
        int sw = font_measure_utf8(s_buf, 1);
        gfx_draw_text_utf8(cv, (cv->width - sw) / 2, 54, s_buf, 1, theme.accent, 230, false);
    }

    draw_visualizer(cv, anim_ms, theme.accent, true, playing);

    if (countdown_ms > 0 && countdown_ms <= 3600) {
        int lit = 3 - (countdown_ms / 1200);
        if (lit < 1) lit = 1;
        if (lit > 3) lit = 3;
        for (int d = 0; d < 3; d++) {
            int cx = cv->width / 2 + (d - 1) * 20;
            bool on = (d < lit);
            gfx_fill_circle_alpha(cv, cx, 118, on ? 5 : 4,
                                  on ? (rgb888_t){255, 255, 255} : theme.accent,
                                  on ? 245 : 80);
        }
    } else {
        const char *hint = playing ? "♪   ♪   ♪" : "PAUSADO";
        int hx = (cv->width - font_measure_utf8(hint, 1)) / 2;
        gfx_draw_text_utf8(cv, hx, 114, hint, 1, (rgb888_t){255, 255, 255},
                           playing ? (uint8_t)(120 + (pulse >> 1)) : 190, false);
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Iniciando reproductor de letras horizontal (%dx%d) + receptor USB Serial", LCD_H_RES, LCD_V_RES);

    /* 1. Instalar driver RX en UART0 para recibir letras en vivo desde la PC */
    s_live_mutex = xSemaphoreCreateMutex();
    assert(s_live_mutex != NULL);
    ESP_ERROR_CHECK(uart_driver_install(LIVE_UART_NUM, LIVE_RX_BUF_SIZE, 0, 0, NULL, 0));
    xTaskCreate(serial_rx_task, "serial_rx", 4096, NULL, 5, NULL);

    /* 2. Boton BOOT (GPIO 0): reinicia demo a 00:00 o vuelve de modo Live a Demo */
    gpio_config_t btn_cfg = {
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = 1ULL << BTN_SYNC_GPIO,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&btn_cfg));

    /* 3. Backlight (apagado durante inicializacion) */
    gpio_config_t bk_gpio_config = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << LCD_PIN_BLK,
    };
    ESP_ERROR_CHECK(gpio_config(&bk_gpio_config));
    ESP_ERROR_CHECK(gpio_set_level(LCD_PIN_BLK, !LCD_BLK_ON_LEVEL));

    /* 4. Bus SPI + panel ST7789V en modo horizontal 240x135 */
    spi_bus_config_t buscfg = {
        .sclk_io_num = LCD_PIN_SCLK,
        .mosi_io_num = LCD_PIN_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_H_RES * LCD_V_RES * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = LCD_PIN_DC,
        .cs_gpio_num = LCD_PIN_CS,
        .pclk_hz = LCD_SPI_CLOCK_HZ,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST, &io_config, &io_handle));

    esp_lcd_panel_handle_t panel_handle = NULL;
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_PIN_RST,
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 1, 0)
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
#else
        .rgb_endian = LCD_RGB_ENDIAN_RGB,
#endif
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io_handle, &panel_config, &panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, true));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel_handle, LCD_SWAP_XY));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel_handle, LCD_MIRROR_X, LCD_MIRROR_Y));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel_handle, LCD_OFFSET_X, LCD_OFFSET_Y));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));

    /* 5. Framebuffer completo DMA (240 x 135 x 2 = 64.8 KB) */
    uint16_t *fb = heap_caps_malloc(LCD_H_RES * LCD_V_RES * sizeof(uint16_t), MALLOC_CAP_DMA);
    assert(fb != NULL);
    gfx_canvas_t canvas = {
        .fb = fb,
        .width = LCD_H_RES,
        .height = LCD_V_RES,
    };

    ESP_ERROR_CHECK(gpio_set_level(LCD_PIN_BLK, LCD_BLK_ON_LEVEL));

    int64_t demo_start_us = esp_timer_get_time();
    section_theme_t cur_theme = get_demo_theme(SEC_INTRO);
    bool btn_was_pressed = false;

    while (1) {
        int64_t now_us = esp_timer_get_time();
        uint32_t anim_ms = (uint32_t)(now_us / 1000);

        /* Boton BOOT reinicia demo (y si estaba en Live vuelve a demo) */
        bool btn_pressed = (gpio_get_level(BTN_SYNC_GPIO) == 0);
        if (btn_pressed && !btn_was_pressed) {
            if (xSemaphoreTake(s_live_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                s_live.active = false;
                xSemaphoreGive(s_live_mutex);
            }
            demo_start_us = now_us;
        }
        btn_was_pressed = btn_pressed;

        /* Tomar fotografia segura del estado Live */
        live_state_t live_snap;
        if (xSemaphoreTake(s_live_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
            live_snap = s_live;
            xSemaphoreGive(s_live_mutex);
        } else {
            memset(&live_snap, 0, sizeof(live_snap));
        }

        if (live_snap.active) {
            /* ==================== MODO LIVE (PC: Spotify / YouTube) ==================== */
            uint32_t live_pos_ms = live_snap.pos_ms;
            if (live_snap.playing && now_us > live_snap.pos_update_us) {
                live_pos_ms += (uint32_t)((now_us - live_snap.pos_update_us) / 1000);
            }
            if (live_pos_ms > live_snap.duration_ms) {
                live_pos_ms = live_snap.duration_ms;
            }

            section_theme_t target = s_live_palettes[live_snap.palette_idx];
            target.label = live_snap.playing ? "LIVE" : "PAUSA";
            cur_theme.bg_top = gfx_lerp_color(cur_theme.bg_top, target.bg_top, 20);
            cur_theme.bg_bot = gfx_lerp_color(cur_theme.bg_bot, target.bg_bot, 20);
            cur_theme.accent = gfx_lerp_color(cur_theme.accent, target.accent, 28);
            cur_theme.label  = target.label;

            bool is_inst = (live_snap.active_word_idx == -2) || (live_snap.curr_line[0] == '\0');
            gfx_fill_vgradient(&canvas, cur_theme.bg_top, cur_theme.bg_bot);
            draw_story_header(&canvas, live_pos_ms, live_snap.duration_ms,
                              live_snap.title, cur_theme, !is_inst);

            if (is_inst) {
                const char *title_s = live_snap.title[0] ? live_snap.title : "Esperando musica...";
                const char *sub_s   = live_snap.artist[0] ? live_snap.artist : live_snap.curr_line;
                draw_now_playing_view(&canvas, anim_ms, title_s, sub_s, 0, live_snap.playing, cur_theme);
            } else {
                /* Dividir curr_line por espacios en palabras */
                char copy[LIVE_TEXT_MAX];
                snprintf(copy, sizeof(copy), "%s", live_snap.curr_line);
                const char *words[24];
                int wcount = 0;
                char *tok = strtok(copy, " ");
                while (tok && wcount < 24) {
                    words[wcount++] = tok;
                    tok = strtok(NULL, " ");
                }
                uint32_t phrase_age = (uint32_t)((now_us - live_snap.line_change_us) / 1000);
                uint32_t word_age   = (uint32_t)((now_us - live_snap.word_change_us) / 1000);

                draw_phrase_words(&canvas,
                                  live_snap.prev_line,
                                  words, wcount,
                                  live_snap.active_word_idx,
                                  live_snap.next_line,
                                  phrase_age, word_age,
                                  true, anim_ms, live_snap.playing, cur_theme);
            }
        } else {
            /* ==================== MODO DEMO OFFLINE (Vestido de Besos) ==================== */
            uint32_t elapsed_ms = (uint32_t)((now_us - demo_start_us) / 1000);
            if (elapsed_ms >= SONG_TOTAL_MS + 3000) {
                demo_start_us = now_us;
                elapsed_ms = 0;
            }

            int idx = find_active_word(elapsed_ms);
            section_theme_t target = get_demo_theme(SONG_LYRICS[idx].section);
            cur_theme.bg_top = gfx_lerp_color(cur_theme.bg_top, target.bg_top, 20);
            cur_theme.bg_bot = gfx_lerp_color(cur_theme.bg_bot, target.bg_bot, 20);
            cur_theme.accent = gfx_lerp_color(cur_theme.accent, target.accent, 28);
            cur_theme.label  = target.label;

            bool is_inst = (SONG_LYRICS[idx].word == NULL) || (elapsed_ms >= SONG_TOTAL_MS);
            gfx_fill_vgradient(&canvas, cur_theme.bg_top, cur_theme.bg_bot);
            draw_story_header(&canvas, elapsed_ms, SONG_TOTAL_MS, SONG_TITLE, cur_theme, !is_inst);

            if (elapsed_ms >= SONG_TOTAL_MS) {
                const char *fin = "Fin ♪";
                int fx = (canvas.width - font_measure_utf8(fin, 2)) / 2;
                gfx_draw_text_utf8(&canvas, fx, 56, fin, 2, (rgb888_t){255, 255, 255}, 240, true);
                draw_visualizer(&canvas, elapsed_ms, cur_theme.accent, false, true);
            } else if (SONG_LYRICS[idx].word == NULL) {
                uint32_t next_time = (idx + 1 < (int)SONG_LYRICS_COUNT)
                                         ? SONG_LYRICS[idx + 1].time_ms
                                         : SONG_TOTAL_MS;
                int32_t rem_ms = (int32_t)next_time - (int32_t)elapsed_ms;
                draw_now_playing_view(&canvas, elapsed_ms, SONG_TITLE, NULL, rem_ms, true, cur_theme);
            } else {
                int first = 0, last = 0;
                get_phrase_bounds(idx, &first, &last);

                char prev_txt[96] = {0};
                if (first > 0 && SONG_LYRICS[first - 1].word != NULL) {
                    int pf = 0, pl = 0;
                    get_phrase_bounds(first - 1, &pf, &pl);
                    build_phrase_text(pf, pl, prev_txt, sizeof(prev_txt));
                }

                char next_txt[96] = {0};
                if (idx == last && last + 1 < (int)SONG_LYRICS_COUNT && SONG_LYRICS[last + 1].word != NULL) {
                    int nf = 0, nl = 0;
                    get_phrase_bounds(last + 1, &nf, &nl);
                    build_phrase_text(nf, nl, next_txt, sizeof(next_txt));
                }

                const char *words[24];
                int wcount = last - first + 1;
                if (wcount > 24) wcount = 24;
                for (int k = 0; k < wcount; k++) {
                    words[k] = SONG_LYRICS[first + k].word;
                }

                draw_phrase_words(&canvas,
                                  prev_txt,
                                  words, wcount,
                                  idx - first,
                                  next_txt,
                                  elapsed_ms - SONG_LYRICS[first].time_ms,
                                  elapsed_ms - SONG_LYRICS[idx].time_ms,
                                  SONG_LYRICS[idx].duration_ms >= 1200,
                                  elapsed_ms, true, cur_theme);
            }
        }

        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel_handle, 0, 0, LCD_H_RES, LCD_V_RES, fb));
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
