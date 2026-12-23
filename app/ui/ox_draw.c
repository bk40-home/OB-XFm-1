/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The screen's parts, after M-Vsynth2's (firmware/src/vs_ui.c): themes, anti-aliased shapes and curves on gfx.c's canvas, the
 * four bands every screen is made of, the knob. Part of the unity build (app.c includes it); it reads nothing of the app's.
 *
 *   head    0 ..  21   the section, the title, a pip a page, a cell a voice
 *   panel  24 .. 127   a picture of what the page does
 *   cells 130 .. 219   KNOB 1 .. 4, left to right as on the panel
 *   foot  222 .. 239
 * A band keeps a hash of what it shows and is drawn and sent (one DMA) only when that changes; k_* = 0: draw it anyway.
 * Shapes take Q4 (1/16 pixel) where they say so. Main loop only. */
#include "gen/ox_knob.h"

typedef struct {
    const char *name;
    uint16_t bg, surf, raised, line, dim, text, theme, accent, warn;
} theme_t;
static const theme_t THEMES[] = {
    {"ICE", RGB(10, 13, 18), RGB(19, 24, 34), RGB(33, 42, 56), RGB(51, 64, 90), RGB(142, 155, 179), RGB(230, 236, 247),
     RGB(77, 184, 255), RGB(255, 209, 102), RGB(255, 140, 40)},
    {"SEA", RGB(11, 15, 16), RGB(20, 26, 28), RGB(35, 44, 47), RGB(52, 66, 74), RGB(143, 160, 166), RGB(232, 240, 240),
     RGB(0, 200, 160), RGB(255, 180, 84), RGB(255, 140, 40)},
    {"EMBER", RGB(16, 13, 11), RGB(27, 22, 19), RGB(45, 37, 32), RGB(70, 58, 50), RGB(168, 152, 140), RGB(243, 234, 226),
     RGB(255, 122, 61), RGB(92, 214, 255), RGB(255, 209, 102)},
    {"ORCHID", RGB(14, 11, 18), RGB(24, 20, 31), RGB(40, 34, 51), RGB(63, 54, 82), RGB(162, 151, 181), RGB(238, 232, 247),
     RGB(208, 123, 255), RGB(125, 255, 176), RGB(255, 140, 40)},
    {"CRT", RGB(6, 10, 6), RGB(13, 20, 13), RGB(24, 36, 24), RGB(39, 64, 42), RGB(127, 168, 132), RGB(216, 245, 216),
     RGB(124, 255, 107), RGB(255, 255, 255), RGB(255, 170, 40)},
    {"PAPER", RGB(242, 239, 232), RGB(231, 227, 217), RGB(251, 250, 246), RGB(189, 183, 169), RGB(92, 88, 79), RGB(26, 25, 23),
     RGB(6, 97, 79), RGB(168, 51, 10), RGB(168, 51, 10)},
};
#define NTHEMES (sizeof THEMES / sizeof THEMES[0])
static struct { uint16_t bg, surf, raised, line, dim, text, theme, accent, warn, fill, grid, rel; } T;

/* a + (b - a) x t / 15, a channel at a time (t 0 .. 15) */
static uint16_t mix565(uint32_t a, uint32_t b, uint32_t t)
{
    const uint32_t u = 15u - t;
    const uint32_t r = (((a >> 11) * u + (b >> 11) * t) * 273u + 2048u) >> 12;
    const uint32_t g = (((a >> 5 & 63u) * u + (b >> 5 & 63u) * t) * 273u + 2048u) >> 12;
    const uint32_t c = (((a & 31u) * u + (b & 31u) * t) * 273u + 2048u) >> 12;
    return (uint16_t)(r << 11 | g << 5 | c);
}
static void theme_set(uint32_t i)
{
    const theme_t *d = &THEMES[i < NTHEMES ? i : 0u];
    T.bg = d->bg; T.surf = d->surf; T.raised = d->raised; T.line = d->line; T.dim = d->dim; T.text = d->text;
    T.theme = d->theme; T.accent = d->accent; T.warn = d->warn;
    T.fill = mix565(T.surf, T.theme, 3);
    T.grid = mix565(T.surf, T.line, 8);
    T.rel = mix565(T.surf, T.theme, 7);
}

/* ---- shapes */
static uint32_t isqrt32(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return r;
}
static void pxa(int32_t x, int32_t y, uint16_t c, uint32_t a)       /* a pixel at coverage a (0 .. 15) */
{
    uint16_t *p;
    y += cv_oy;
    if (!a || (uint32_t)x >= cv_w || (uint32_t)y >= cv_h) return;
    p = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    *p = a >= 15u ? swap16(c) : swap16(mix565(swap16(*p), c, a));
}
static uint32_t cover(int32_t q) { return q <= 0 ? 0u : q >= 16 ? 15u : (uint32_t)q * 15u / 16u; }
static void fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { if (w > 0 && h > 0) cv_rect(x, y, w, h, c); }

static void rrect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)   /* round corners */
{
    int32_t i, j;
    if (w <= 0 || h <= 0) return;
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    fill(x + r, y, w - 2 * r, h, c);
    fill(x, y + r, r, h - 2 * r, c);
    fill(x + w - r, y + r, r, h - 2 * r, c);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            const int32_t dx = (r - i) * 16 - 8, dy = (r - j) * 16 - 8;
            const uint32_t a = cover(r * 16 + 8 - (int32_t)isqrt32((uint32_t)(dx * dx + dy * dy)));
            pxa(x + i, y + j, c, a); pxa(x + w - 1 - i, y + j, c, a);
            pxa(x + i, y + h - 1 - j, c, a); pxa(x + w - 1 - i, y + h - 1 - j, c, a);
        }
}
static void rframe(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t border, uint16_t inside)
{
    rrect(x, y, w, h, r, border);
    rrect(x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 0, inside);
}
static void disc(int32_t cx, int32_t cy, int32_t rq, uint16_t c)    /* Q4 */
{
    int32_t x, y;
    for (y = (cy - rq) >> 4; y <= (cy + rq) >> 4; y++)
        for (x = (cx - rq) >> 4; x <= (cx + rq) >> 4; x++) {
            const int32_t dx = x * 16 + 8 - cx, dy = y * 16 + 8 - cy;
            pxa(x, y, c, cover(rq + 8 - (int32_t)isqrt32((uint32_t)(dx * dx + dy * dy))));
        }
}
static void seg(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t w, uint16_t c)     /* a line, round ends; Q4 */
{
    const int32_t dx = bx - ax, dy = by - ay, hw = w / 2, len = (int32_t)isqrt32((uint32_t)(dx * dx + dy * dy));
    int32_t x, y, ux, uy;
    if (len < 2) { disc(ax, ay, hw, c); return; }
    ux = dx * 4096 / len; uy = dy * 4096 / len;
    for (y = ((ay < by ? ay : by) - hw - 16) >> 4; y <= ((ay > by ? ay : by) + hw + 16) >> 4; y++)
        for (x = ((ax < bx ? ax : bx) - hw - 16) >> 4; x <= ((ax > bx ? ax : bx) + hw + 16) >> 4; x++) {
            int32_t rx = x * 16 + 8 - ax, ry = y * 16 + 8 - ay, d;
            const int32_t along = (rx * ux + ry * uy) >> 12;
            if (along > len) { rx -= dx; ry -= dy; }
            if (along < 0 || along > len) d = (int32_t)isqrt32((uint32_t)(rx * rx + ry * ry));
            else { d = (rx * uy - ry * ux) >> 12; if (d < 0) d = -d; }
            pxa(x, y, c, cover(hw + 8 - d));
        }
}
static void star(int32_t cx, int32_t cy, uint16_t c)                /* a favourite's, about 14 px across */
{
    static const int8_t P5[5][2] = {{0, -112}, {107, -35}, {66, 91}, {-66, 91}, {-107, -35}};
    uint32_t k;
    for (k = 0; k < 5u; k++) {
        const int8_t *a = P5[k], *b = P5[(k + 2u) % 5u];
        seg(cx * 16 + 8 + a[0], cy * 16 + 8 + a[1], cx * 16 + 8 + b[0], cy * 16 + 8 + b[1], 22, c);
    }
}
static void vspan(int32_t x, int32_t lo, int32_t hi, uint16_t c)    /* a column's rows lo .. hi, Q4 */
{
    int32_t r;
    if (lo < 0) lo = 0;
    for (r = lo >> 4; r * 16 < hi; r++) {
        const int32_t t = r * 16 > lo ? r * 16 : lo, b = r * 16 + 16 < hi ? r * 16 + 16 : hi;
        if (b > t) pxa(x, r, c, (uint32_t)(b - t) * 15u / 16u);
    }
}
/* a curve: yq[i] (Q4 rows) at column x0 + i; w its stroke, Q4; dash: 4 columns of every 8 */
static void curve(const int16_t *yq, uint32_t n, int32_t x0, int32_t w, uint16_t c, int dash)
{
    uint32_t i;
    for (i = 0; i + 1u < n; i++) {
        const int32_t a = yq[i], b = yq[i + 1u];
        if (!dash || !(i & 4u)) vspan(x0 + (int32_t)i, (a < b ? a : b) - w / 2, (a > b ? a : b) + w / 2 + 8, c);
    }
}
static void under(const int16_t *yq, uint32_t n, int32_t x0, int32_t base, uint16_t c)     /* between a curve and a row */
{
    uint32_t i;
    for (i = 0; i + 1u < n; i++) {
        const int32_t y = (yq[i] + yq[i + 1u]) / 2 + 8;
        if (y < base) vspan(x0 + (int32_t)i, y, base, c);
        else vspan(x0 + (int32_t)i, base, y, c);
    }
}

/* text cut to w px (two dots if it is cut), aligned on x: 0 left, 1 centre, 2 right; -> its end */
static int32_t text(int32_t x, int32_t y, int32_t w, const felucca_font_t *f, const char *s, uint16_t c, int align)
{
    char b[48];
    int32_t tw = text_w(f, s);
    if (tw > w) {
        uint32_t n = 0;
        tw = text_w(f, "..");
        while (s[n] && n < sizeof b - 3u && tw + f->adv[glyph(f, (uint8_t)s[n])] <= w) { tw += f->adv[glyph(f, (uint8_t)s[n])]; b[n] = s[n]; n++; }
        b[n++] = '.'; b[n++] = '.'; b[n] = 0;
        s = b;
    }
    return cv_text(align == 1 ? x - tw / 2 : align == 2 ? x - tw : x, y, f, s, c);
}
static int32_t chip(int32_t x, int32_t y, const char *s, uint16_t c)    /* a label on a plate, its right edge at x; -> its left */
{
    const int32_t w = text_w(&FONT_XS, s) + 8;
    rrect(x - w, y, w, 16, 3, T.raised);
    cv_text(x - w + 4, y, &FONT_XS, s, c);
    return x - w;
}

/* ---- the bands */
enum { Y_HEAD = 0, H_HEAD = 22, Y_PANEL = 24, H_PANEL = 104, Y_CELL = 130, H_CELL = 90, Y_FOOT = 222, H_FOOT = 18 };
enum { PX0 = 10, PW = 220, PY0 = 32, PY1 = 120 };                   /* the plot inside the panel */
static uint32_t k_head, k_panel, k_cell[4], k_foot, t_panel;

static uint32_t hsh(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t hstr(uint32_t h, const char *s) { while (*s) h = hsh(h, (uint8_t)*s++); return h; }
#define HASH0 2166136261u

/* n pips, the i-th lit; voices: 2 bits each, 2 held, 1 sounding on */
static void band_head(const char *sect, uint16_t sc, const char *title, uint32_t n, uint32_t i, uint32_t voices, uint32_t nv)
{
    const uint32_t key = hsh(hsh(hsh(hstr(hstr(HASH0, sect), title), n << 8 | i), voices), sc);
    const int32_t vx = 235 - 4 * (int32_t)nv;
    uint32_t k;
    int32_t x;
    if (key == k_head) return;
    k_head = key;
    cv_begin(240, H_HEAD, T.surf);
    x = 5 + text_w(&FONT_XS, sect) + 8;
    rframe(5, 3, x - 5, 16, 3, sc, T.surf);
    cv_text(9, 3, &FONT_XS, sect, sc);
    x = text(x + 6, 3, vx - x - 12, &FONT_B, title, T.text, 0) + 6;
    for (k = 0; n > 1u && k < n && x + 5 < vx - 3; k++, x += 6) fill(x, 10, 4, 3, k == i ? T.theme : T.line);
    for (k = 0; k < nv; k++) {
        const uint32_t s = voices >> (2u * k) & 3u;
        fill(vx + (int32_t)k * 4, 6, 3, 10, s == 2u ? T.theme : s ? T.rel : T.line);
    }
    cv_blit(0, Y_HEAD);
}
static void band_foot(const char *left, uint16_t lc, const char *right, uint16_t rc)
{
    const uint32_t key = hsh(hsh(hstr(hsh(hstr(HASH0, left), 1u), right), lc), rc);
    if (key == k_foot) return;
    k_foot = key;
    cv_begin(240, H_FOOT, T.bg);
    fill(0, 0, 240, 1, T.line);
    text(6, 2, 222 - text_w(&FONT_XS, right), &FONT_XS, left, lc, 0);
    text(234, 2, 200, &FONT_XS, right, rc, 2);
    cv_blit(0, Y_FOOT);
}
static void band_panel(uint32_t key, uint32_t least_ms, void (*draw)(void))     /* least_ms: between two, for what moves */
{
    if (key == k_panel || (k_panel && plat_ms() - t_panel < least_ms)) return;
    k_panel = key;
    t_panel = plat_ms();
    cv_begin(240, H_PANEL, T.bg);
    cv_oy = -Y_PANEL;                       /* (the graphs draw at the screen's rows) */
    rrect(4, Y_PANEL, 232, H_PANEL, 4, T.surf);
    draw();
    cv_oy = 0;
    cv_blit(0, Y_PANEL);
}

/* ---- the knob */
enum { K_NONE = 100, K_READ };              /* besides OX_W_*: an empty place; a reading, not a knob */
typedef struct {
    uint8_t w, n, idx, hot, off;            /* CHOICE: the idx-th of n; the knob in hand; off: of no use just now */
    int16_t v, c;                           /* 0 .. 3840 round the sweep: the value, the centre */
    const char *label;
    char val[20];
} knob_t;

static int16_t sweep(int32_t v, int32_t top) { return (int16_t)(top > 0 ? clamp(v, 0, top) * 3840 / top : 0); }

static void band_cell(uint32_t c, const knob_t *k)
{
    const uint16_t ink = k->off ? T.dim : k->hot ? T.accent : T.theme, track = k->off ? T.grid : T.line;
    const uint32_t key = hsh(hsh(hstr(hstr(HASH0, k->label), k->val), (uint32_t)k->w << 24 | (uint32_t)k->n << 16 | (uint32_t)k->idx << 8 | (uint32_t)k->off << 1 | k->hot),
                             (uint32_t)(uint16_t)k->v << 16 | (uint16_t)k->c);
    const int32_t ox = 6, oy = 2;
    int32_t x, y;
    if (key == k_cell[c]) return;
    k_cell[c] = key;
    cv_begin(60, H_CELL, T.bg);
    if (c) fill(0, 4, 1, 78, T.grid);
    if (k->w == K_NONE) { disc(30 * 16, 26 * 16, 32, T.line); cv_blit(60u * c, Y_CELL); return; }
    if (k->w == OX_W_SWITCH) {
        rframe(11, 16, 38, 20, 10, k->idx ? ink : track, k->idx && !k->off ? T.fill : T.bg);
        disc((k->idx ? 39 : 21) * 16, 26 * 16, 104, k->idx ? ink : T.dim);
    } else if (k->w == K_READ) {
        text(30, 14, 58, &FONT_M, k->val, k->hot ? T.warn : T.text, 1);
    } else {
        const int32_t part = k->w == OX_W_CHOICE && k->n ? 3840 / k->n : 3840, gap = k->n > 8u ? 24 : 40;
        const int32_t lo = k->w == OX_W_CENTRE ? (k->c < k->v ? k->c : k->v) : 0, hi = k->w == OX_W_CENTRE ? (k->c > k->v ? k->c : k->v) : k->v;
        float a, s, d;
        for (y = 0; y < KNOB_N; y++)
            for (x = 0; x < KNOB_N; x++) {
                const uint32_t i = (uint32_t)(y * KNOB_N + x), rc = KNOB_RING[i] >> 4, cap = KNOB_CAP[i] >> 4, rim = KNOB_CAP[i] & 15u;
                if (rc && KNOB_ANG[i] <= 240u) {
                    const int32_t q = (int32_t)KNOB_ANG[i] * 16 + 8;
                    if (k->w == OX_W_CHOICE) {
                        const int32_t at = q / part, in = q - at * part;
                        if (in >= gap && in <= part - gap) pxa(ox + x, oy + y, at == k->idx ? ink : track, rc);
                    } else {                /* lit lo .. hi, its ends a pixel soft */
                        int32_t f = q < lo ? 16 - (lo - q) / 3 : q > hi ? 16 - (q - hi) / 3 : 16;
                        if (hi == lo || f < 0) f = 0;
                        pxa(ox + x, oy + y, mix565(track, ink, (uint32_t)f * 15u / 16u), rc);
                    }
                }
                if (cap) pxa(ox + x, oy + y, k->off ? T.surf : T.raised, cap);
                if (k->hot && rim) pxa(ox + x, oy + y, T.accent, rim);
            }
        if (k->w == OX_W_CENTRE) seg((ox + 24) * 16, (oy + 1) * 16 + 4, (ox + 24) * 16, (oy + 3) * 16, 20, T.dim);
        a = k->w == OX_W_CHOICE && k->n ? (float)(k->idx * 2 + 1) / (float)(2 * k->n) : (float)k->v / 3840.0f;
        s = fm_sinf((a - 0.5f) * 4.71238898f);
        d = -fm_cosf((a - 0.5f) * 4.71238898f);
        seg((ox + 24) * 16 + (int32_t)(s * 72.0f), (oy + 24) * 16 + (int32_t)(d * 72.0f), (ox + 24) * 16 + (int32_t)(s * 176.0f),
            (oy + 24) * 16 + (int32_t)(d * 176.0f), 34, k->off ? T.dim : T.text);
    }
    text(30, 53, 58, &FONT_XS, k->label, T.dim, 1);
    if (k->w != K_READ) {
        const uint16_t vc = k->off ? T.dim : k->hot ? T.accent : T.text;
        if (text_w(&FONT_B, k->val) <= 58) text(30, 69, 58, &FONT_B, k->val, vc, 1);
        else text(30, 70, 60, &FONT_XS, k->val, vc, 1);
    }
    cv_blit(60u * c, Y_CELL);
}

static void screen_new(void)                /* everything again */
{
    uint32_t k;
    lcd_fill(0, 0, 240, 240, T.bg);
    k_head = k_panel = k_foot = 0;
    for (k = 0; k < 4u; k++) k_cell[k] = 0;
}
