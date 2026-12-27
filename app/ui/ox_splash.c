/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The first screen: a filter opening, the name. The platform shows it while it starts (app.h APP_SPLASH), before app_init and so
 * before the settings are read: always in the first theme. It then stays for SPLASH_MS, or until something is touched; the keys play
 * meanwhile. Part of the unity build. Main loop only. */
#define SPLASH_MS 1500u
#define SPLASH_CURVES 7
static uint32_t splash_t;                   /* since when it is held; 0: not */
static uint8_t splash_boot;                 /* set by app_init: a start, not a screen drawn again after the platform's own */

void app_splash(void)
{
    static int16_t y[241] PLAT_POOL;
    int32_t c, x;
    theme_set(0);
    lcd_fill(0, 0, 240, 240, T.bg);
    cv_begin(240, 128, T.bg);
    for (x = 20; x < 240; x += 40) fill(x, 8, 1, 116, T.surf);
    for (c = 0; c < SPLASH_CURVES; c++) {   /* a resonant low-pass, its cutoff half an octave further each time */
        const float fc = 60.0f + 21.0f * (float)c;
        const int top = c == SPLASH_CURVES - 1;
        for (x = 0; x <= 240; x++) {
            const float r2 = fm_exp2f(((float)x - fc) * (1.0f / 21.0f)), a = 1.0f - r2;
            const float db = -3.0103f * fm_log2f(a * a + r2 * 0.05f);
            y[x] = (int16_t)(fm_clampf(62.0f - 3.6f * db, 2.0f, 134.0f) * 16.0f);
        }
        if (top) under(y, 241, 0, 128 * 16, mix565(T.bg, T.theme, 2));
        curve(y, 241, 0, top ? 40 : 20, top ? T.accent : mix565(T.line, T.theme, (uint32_t)(c * 15 / (SPLASH_CURVES - 1))), 0);
    }
    cv_blit(0, 12);
    cv_begin(240, 78, T.bg);
    text(120, 0, 236, &FONT_L, APP_NAME, T.text, 1);
    text(120, 38, 236, &FONT_XS, APP_TAGLINE, T.theme, 1);
    text(120, 57, 236, &FONT_XS, "12 VOICES    620 PATCHES", T.dim, 1);
    cv_blit(0, 150);
}
static void splash_hold(void)               /* (the simulator, and a crash's note, drew over it: once more) */
{
    if (!splash_boot) return;
    splash_boot = 0;
    app_splash();
    splash_t = plat_ms() | 1u;
}
static int splash_on(void)
{
    if (splash_t && (since(splash_t) >= SPLASH_MS || in.btn || in.keys || ui.col_t || ui.br_over || ui.view != V_HOME)) splash_t = 0;
    return splash_t != 0u;
}
