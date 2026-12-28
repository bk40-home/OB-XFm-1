/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* What's new: shown once after the start screen, to an FM-1 that had an earlier version. The settings keep how many of NEWS this one has
 * been told (set.news). A new FM-1 is told none. Any button or knob goes on to the next, then to the player; the keys play meanwhile.
 * To tell something with a release: add it at the END of NEWS. Never take one out or change the order: they are known by their place.
 * Part of the unity build. Main loop only. */
#define NEWS_MOST 4u                        /* after a long time without an update: the last ones only */
static const struct { const char *title, *line[3], *where[2]; } NEWS[] = {
    /* a title of 26 characters, lines of 38, at most: tests/news.txt draws them */
    {"68 NEW PATCHES FOR U1", {"IF YOUR U1 WAS EMPTY, THEY ARE IN IT.", "IF NOT, YOUR OWN ARE STILL THERE.", "TO SWAP THEM, SAVE A COPY FIRST."}, {"GLO, GLOBAL 2", "KNOB 4: BANKS"}},
};
#define NNEWS ((uint32_t)(sizeof NEWS / sizeof NEWS[0]))
_Static_assert(sizeof NEWS / sizeof NEWS[0] < 255u, "set.news is a byte");

static int splash_on(void);                 /* (ox_splash.c) */
static int news_on(void) { return set.news < NNEWS; }
static void news_load(void)                 /* with the settings; told already, or new: nothing */
{
    if (set.news > NNEWS) set.news = (uint8_t)NNEWS;        /* (a later version was here) */
    if (set.news + NEWS_MOST < NNEWS) set.news = (uint8_t)(NNEWS - NEWS_MOST);
}
static void news_say(void)
{
    char t[ANN_MAX], *p = put(t, "WHAT'S NEW, ");
    uint32_t i;
    p = put(p, NEWS[set.news].title);
    for (i = 0; i < 3u; i++) if (NEWS[set.news].line[i]) { p = put(p, ". "); p = put(p, NEWS[set.news].line[i]); }
    for (i = 0; i < 2u; i++) if (NEWS[set.news].where[i]) { p = put(p, i ? ", " : ". "); p = put(p, NEWS[set.news].where[i]); }
    ann_say(t, 0, ANN_NOW);
}
static int news_in(void)                    /* 1: it has the buttons and the knobs */
{
    static const uint8_t EN[] = {EN_PRESET, EN_ALGO, EN_SELECT, EN_K1, EN_K1 + 1, EN_K1 + 2, EN_K1 + 3};
    static uint32_t spin;                   /* a knob went on, and has not rested since: its other clicks go nowhere */
    uint32_t i, btn, any, moved = 0;
    if ((!news_on() && !spin) || splash_on()) return 0;
    if (news_on() || since(spin) < 400u) for (i = 0; i < sizeof EN; i++) moved |= (uint32_t)(plat_enc(EN[i]) != 0);
    if (spin) {
        if (moved) spin = plat_ms() | 1u;
        else if (since(spin) >= 400u) spin = 0;
        moved = 0;
    }
    if (!news_on()) return 0;               /* (the buttons are the player's again at once) */
    btn = plat_buttons();
    any = btn & ~in.btn;
    in.btn = btn;
    if (moved) spin = plat_ms() | 1u;
    if (!any && !moved) return 1;
    set.news++;
    set_touch();
    ui.fresh = 1;
    if (ann_on()) view_say();
    return 1;
}

static void p_news(void)
{
    uint32_t i;
    text(120, 32, 224, &FONT_B, NEWS[set.news].title, T.accent, 1);
    for (i = 0; i < 3u; i++) if (NEWS[set.news].line[i]) text(120, 60 + (int32_t)i * 19, 228, &FONT_XS, NEWS[set.news].line[i], T.text, 1);
}
static void v_news(void)
{
    char s[12];
    uint32_t i;
    band_head("NEW", T.accent, "WHAT'S NEW", 0, 0, voice_bits(), OX_VOICES);
    band_panel(set.news + 1u, 0u, p_news);
    if (ui.fresh) {
        cv_begin(240, H_CELL, T.bg);
        for (i = 0; i < 2u; i++) if (NEWS[set.news].where[i]) text(120, 22 + (int32_t)i * 24, 228, &FONT_B, NEWS[set.news].where[i], T.theme, 1);
        cv_blit(0, Y_CELL);
    }
    s[0] = 0;
    if (NNEWS - set.news > 1u) put(num(s, NNEWS - set.news - 1u), " MORE");
    band_foot("ANY BUTTON OR KNOB: GO ON", T.dim, s, T.dim);
}
