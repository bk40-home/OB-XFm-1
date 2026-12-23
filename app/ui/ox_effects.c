/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The effects' pages (FX): their settings, one set for every patch, their words and pictures. After M-vance's (mv_ui.c, mv_kui.c).
 * Part of the unity build; the sound is fx/ox_fx, which app.c's fx_send reaches. Main loop only. */
#define FX_MAGIC 0x3146584Fu                /* "OXF1" */
enum { FX_ON = OX_FX_N, FX_IDS };           /* besides OX_FX_*: all of them at once, on or off */
static struct {
    uint32_t magic;
    uint8_t v[FX_IDS];
} fxs;
static uint32_t fx_t0;                      /* when one changed last; 0: saved */

static const struct { const char *title; uint8_t id[4]; } FX_PAGE[NFX] = {
    {"EFFECTS", {FX_ON, OX_FX_CHORUS, OX_FX_DELAY, OX_FX_REVERB}},
    {"CHORUS", {OX_FX_CHORUS_TYPE, OX_FX_CHORUS, OX_FX_CHORUS_SYNC, OX_NONE}},
    {"DELAY", {OX_FX_DELAY_TYPE, OX_FX_DELAY_TIME, OX_FX_DELAY_BACK, OX_FX_DELAY}},
    {"DELAY SYNC", {OX_FX_DELAY_SYNC, OX_FX_DELAY_TIME, OX_NONE, OX_NONE}},
    {"REVERB", {OX_FX_REVERB, OX_FX_SIZE, OX_FX_HIDAMP, OX_FX_LODAMP}},
    {"REVERB TONE", {OX_FX_LOWPASS, OX_FX_HIPASS, OX_FX_FREEZE, OX_NONE}},
};
/* under a knob; and for the screen reader */
static const char *const FX_LABEL[FX_IDS] = {"TYPE", "LEVEL", "TYPE", "TIME", "FEEDBACK", "LEVEL", "LEVEL", "SIZE", "HI DAMP", "LO DAMP",
                                             "LOWPASS", "HIPASS", "FREEZE", "SYNC", "SYNC", "ALL"};
static const char *const FX_NAME[FX_IDS] = {"CHORUS TYPE", "CHORUS LEVEL", "DELAY TYPE", "DELAY TIME", "DELAY FEEDBACK", "DELAY LEVEL",
    "REVERB LEVEL", "REVERB SIZE", "HIGH DAMPING", "LOW DAMPING", "REVERB LOWPASS", "REVERB HIPASS", "FREEZE", "DELAY SYNC", "CHORUS SYNC", "EFFECTS"};
static const uint8_t FX_TOP[FX_IDS] = {OX_FX_CHORUSES - 1u, 127, OX_FX_DELAYS - 1u, 127, 127, 127, 127, 127, 127, 127, 127, 127, 1,
                                       OX_FX_DELAY_SYNCS - 1u, OX_FX_SYNCS - 1u, 1};

/* what the render gets: the CPU test's, or these; ALL off is every level at 0 */
static void fx_now(void)
{
    static const ox_fx_set_t FULL = {{[OX_FX_CHORUS_TYPE] = 6, [OX_FX_CHORUS] = 127, [OX_FX_DELAY_TIME] = 86, [OX_FX_DELAY_BACK] = 90,
        [OX_FX_DELAY] = 90, [OX_FX_REVERB] = 90, [OX_FX_SIZE] = 100, [OX_FX_HIDAMP] = 60, [OX_FX_LODAMP] = 60, [OX_FX_LOWPASS] = 60,
        [OX_FX_HIPASS] = 60}};              /* every filter of theirs works */
    ox_fx_set_t s;
    uint32_t i;
    if (ui.test == 3u) { fx_send(&FULL); return; }
    for (i = 0; i < OX_FX_N; i++) s.v[i] = fxs.v[i];
    if (ui.test || !fxs.v[FX_ON]) s.v[OX_FX_CHORUS] = s.v[OX_FX_DELAY] = s.v[OX_FX_REVERB] = 0;
    fx_send(&s);
}
static void fx_load(void)
{
    static const uint8_t DEF[FX_IDS] = {[OX_FX_CHORUS_TYPE] = 1, [OX_FX_DELAY_TIME] = 76, [OX_FX_DELAY_BACK] = 45, [OX_FX_SIZE] = 80,
                                        [OX_FX_HIDAMP] = 40, [OX_FX_LODAMP] = 20, [FX_ON] = 1};     /* the levels at 0: no effect */
    uint32_t i;
    int ok = plat_store_load(OBJ_FX, &fxs, sizeof fxs) == (int)sizeof fxs && fxs.magic == FX_MAGIC;
    for (i = 0; i < FX_IDS; i++) if (fxs.v[i] > FX_TOP[i]) ok = 0;
    if (!ok) { fxs.magic = FX_MAGIC; for (i = 0; i < FX_IDS; i++) fxs.v[i] = DEF[i]; }
    fx_now();
}
static void fx_service(uint32_t now)        /* saved as the settings are; a FREEZE is not kept over a power-off */
{
    uint8_t freeze;
    if (!fx_t0 || since(fx_t0) < 4000u || sounding()) return;
    freeze = fxs.v[OX_FX_FREEZE];
    fxs.v[OX_FX_FREEZE] = 0;
    fx_t0 = plat_store_save(OBJ_FX, &fxs, sizeof fxs) == 0 ? 0u : now | 1u;
    fxs.v[OX_FX_FREEZE] = freeze;
}

static uint32_t fx_id(uint32_t k) { return ui.view >= V_FX && ui.view < V_SEQ ? FX_PAGE[ui.view - V_FX].id[k & 3u] : OX_NONE; }
static const char *fx_label(uint32_t id)
{
    static const char *const MIX[4] = {"ALL", "CHORUS", "DELAY", "REVERB"};
    return ui.view == V_FX ? MIX[id == FX_ON ? 0 : id == OX_FX_CHORUS ? 1 : id == OX_FX_DELAY ? 2 : 3] : FX_LABEL[id];
}
/* the delay's two times, ms, as mv_fx works them out: TYPE's longest x TIME, or SYNC's note; the lines hold OX_FX_DELAY_MS */
static void fx_times(uint32_t ms[2])
{
    static const uint16_t MOST[OX_FX_DELAYS] = {625, 625, 156, 156, 1250};
    static const uint8_t FREE[OX_FX_DELAYS][2] = {{25, 12}, {12, 25}, {2, 1}, {1, 1}, {1, 1}}, HELD[OX_FX_DELAYS][2] = {{2, 1}, {1, 2}, {2, 1}, {1, 1}, {1, 1}};
    const uint32_t type = fxs.v[OX_FX_DELAY_TYPE], ticks = ox_fx_ticks[fxs.v[OX_FX_DELAY_SYNC]];
    const uint8_t *r = ticks ? HELD[type] : FREE[type];
    uint32_t i;
    ms[0] = ticks ? ticks * 25000u / bpm10() : (uint32_t)fxs.v[OX_FX_DELAY_TIME] * MOST[type] / 127u;
    if (ms[0] < 10u) ms[0] = 10u;
    ms[1] = ms[0] * r[0] / r[1];
    for (i = 0; i < 2u; i++) if (ms[i] > OX_FX_DELAY_MS) ms[i] = OX_FX_DELAY_MS;
}
static void fx_text(char *b, uint32_t id)
{
    static const char *const CHORUS[OX_FX_CHORUSES] = {"CHO SLOW", "CHO MID", "CHO FAST", "CHO CLEAR", "FL SLOW", "FL DEEP", "FL FAST", "PHASER",
                                                       "JET", "TWIST", "STILL 1", "STILL 2"};
    static const char *const DELAY[OX_FX_DELAYS] = {"PAN L-R", "PAN R-L", "PAN SHORT", "MONO", "MONO LONG"};
    static const char *const SYNC[OX_FX_SYNCS] = {"OFF", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/1T",
        "1/2.", "1/1", "2/1T", "1/1.", "2/1", "3 BARS", "4 BARS", "5 BARS", "6 BARS", "7 BARS", "8 BARS"};
    const uint32_t v = fxs.v[id];
    uint32_t ms[2];
    if (id == OX_FX_CHORUS_TYPE) put(b, CHORUS[v]);
    else if (id == OX_FX_DELAY_TYPE) put(b, DELAY[v]);
    else if (id == OX_FX_DELAY_SYNC || id == OX_FX_CHORUS_SYNC) put(b, SYNC[v]);
    else if (id == OX_FX_FREEZE || id == FX_ON) put(b, v ? "ON" : "OFF");
    else if (id == OX_FX_DELAY_TIME) { fx_times(ms); put(num(b, ms[0]), " MS"); }
    else put(num(b, (v * 200u + 127u) / 254u), "%");
}
static int fx_used(uint32_t id)             /* 0: it does nothing as the others are */
{
    if (id == FX_ON) return 1;
    if (!fxs.v[FX_ON]) return 0;
    if (id == OX_FX_CHORUS_TYPE) return fxs.v[OX_FX_CHORUS] != 0u;
    if (id == OX_FX_CHORUS_SYNC) return fxs.v[OX_FX_CHORUS] && fxs.v[OX_FX_CHORUS_TYPE] < 10u;
    if (id == OX_FX_DELAY_TIME) return fxs.v[OX_FX_DELAY] && !fxs.v[OX_FX_DELAY_SYNC];
    if (id == OX_FX_DELAY_TYPE || id == OX_FX_DELAY_BACK || id == OX_FX_DELAY_SYNC) return fxs.v[OX_FX_DELAY] != 0u;
    if (id >= OX_FX_SIZE && id <= OX_FX_FREEZE) return fxs.v[OX_FX_REVERB] && (id < OX_FX_SIZE || id > OX_FX_LODAMP || !fxs.v[OX_FX_FREEZE]);
    return 1;
}
static void fx_turn(uint32_t k, int32_t e, int32_t fast)     /* fast: times as far, for what goes to 127 */
{
    const uint32_t id = fx_id(k);
    char v[16];
    int32_t n;
    if (id == OX_NONE) return;
    n = clamp((int32_t)fxs.v[id] + (FX_TOP[id] < 127u ? e : e * fast), 0, FX_TOP[id]);
    if (n != fxs.v[id]) {
        fxs.v[id] = (uint8_t)n;
        fx_t0 = plat_ms() | 1u;
        fx_now();
    }
    if (!fxs.v[FX_ON] && id != FX_ON) message("EFFECTS ARE OFF:", "FX, KNOB 1");
    fx_text(v, id);
    say_knob(FX_NAME[id], v);
}

/* ---- the pictures */
static float fxv(uint32_t id) { return (float)fxs.v[id] * (1.0f / 127.0f); }
static void p_fx_mix(void)
{
    static const char *const NAME[3] = {"CHORUS", "DELAY", "REVERB"};
    static const uint8_t ID[3] = {OX_FX_CHORUS, OX_FX_DELAY, OX_FX_REVERB};
    uint32_t i;
    char s[16];
    for (i = 0; i < 3u; i++) {
        const int32_t y = 37 + (int32_t)i * 28, w = (int32_t)fxs.v[ID[i]] * 116 / 127;
        const uint16_t c = !fxs.v[FX_ON] ? T.dim : hot(i + 1u) ? T.accent : T.theme;
        text(PX0 + 2, y - 4, 64, &FONT_XS, NAME[i], T.dim, 0);
        rrect(PX0 + 64, y, 116, 8, 4, T.raised);
        if (w) rrect(PX0 + 64, y, w < 8 ? 8 : w, 8, 4, c);
        fx_text(s, ID[i]);
        text(PX0 + PW, y - 4, 38, &FONT_XS, fxs.v[ID[i]] ? s : "OFF", fxs.v[ID[i]] ? T.text : T.dim, 2);
        if (i != 2u) fx_text(s, i ? OX_FX_DELAY_TYPE : OX_FX_CHORUS_TYPE);
        else put(s, fxs.v[OX_FX_FREEZE] ? "FROZEN" : "PLATE");
        text(PX0 + 64, y + 9, 100, &FONT_XS, s, T.dim, 0);
    }
}
static void p_fx_chorus(void)               /* the two sides' delay as it swings; flangers and phaser: the comb */
{
    const uint32_t type = fxs.v[OX_FX_CHORUS_TYPE];
    const float amp = 6.0f + fxv(OX_FX_CHORUS) * 28.0f, mid = (float)(PY0 + PY1) * 0.5f;
    int32_t x, side;
    char s[16];
    grid(8, 4);
    if (type < 4u || type == 9u) {
        for (side = 1; side >= 0; side--) {
            for (x = 0; x <= PW; x++) {
                const float t = (float)x * (1.0f / (float)PW), a = type == 9u ? t * t * 6.0f : t * (float)(1u + type);
                yv[x] = row(mid + (side ? amp : -amp) * fm_sinf(6.28318531f * (a - (float)(int32_t)a)));
            }
            curve(yv, PW + 1, PX0, 24, side ? T.rel : T.theme, 0);
        }
        text(PX0 + 2, PY1 - 14, 180, &FONT_XS, "DELAY OF EACH SIDE", T.dim, 0);
    } else {
        const float teeth = type < 7u ? 3.0f + 1.5f * (float)(type - 4u) : type == 7u ? 1.0f : type == 8u ? 2.5f : type == 10u ? 2.0f : 5.0f;
        for (x = 0; x <= PW; x++) {
            const float a = (float)x * (1.0f / (float)PW) * teeth, y = fm_sinf(3.14159265f * (a - (float)(int32_t)a));
            yv[x] = row((float)PY1 - 6.0f - 74.0f * (1.0f - fxv(OX_FX_CHORUS) * (1.0f - y)));
        }
        plot(T.theme, 1, PY1, 0);
        text(PX0 + 2, PY1 - 14, 180, &FONT_XS, "FREQUENCY", T.dim, 0);
    }
    fx_text(s, OX_FX_CHORUS_TYPE);
    chip(PX0 + PW, PY0 - 4, s, T.theme);
}
static void p_fx_delay(void)                /* the echoes where they fall, 2 s across: the left above, the right below */
{
    const int32_t mid = (PY0 + PY1) / 2, x0 = PX0 + 14, w = PW - 16;
    uint32_t ms[2], side, k;
    int32_t cx;
    char s[24];
    fx_times(ms);
    for (k = 0; k <= 4u; k++) fill(x0 + (int32_t)k * w / 4, PY0, 1, PY1 - PY0, T.grid);
    fill(PX0, mid, PW, 1, T.line);
    text(PX0 + 2, PY0 + 14, 10, &FONT_XS, "L", T.dim, 0);
    text(PX0 + 2, PY1 - 26, 10, &FONT_XS, "R", T.dim, 0);
    for (side = 0; side < 2u; side++) {
        float g = fxv(OX_FX_DELAY);
        for (k = 0; k * ms[side] <= 2000u && g > 0.02f; k++) {
            const int32_t h = (int32_t)((k ? g : 1.0f) * 28.0f) + 1, x = x0 + (int32_t)(k * ms[side]) * w / 2000;
            fill(x, side ? mid + 2 : mid - 1 - h, 3, h, k ? T.theme : T.text);
            if (k) g *= fxv(OX_FX_DELAY_BACK);
        }
    }
    fx_text(s, OX_FX_DELAY_TYPE);
    cx = chip(PX0 + PW, PY0 - 4, s, T.theme);
    fx_text(s, fxs.v[OX_FX_DELAY_SYNC] ? OX_FX_DELAY_SYNC : OX_FX_DELAY_TIME);
    chip(cx - 4, PY0 - 4, s, T.dim);
    if (ms[0] == OX_FX_DELAY_MS || ms[1] == OX_FX_DELAY_MS) text(PX0 + PW, PY1 - 12, 200, &FONT_XS, "HELD AT 900 MS, THE LONGEST", T.warn, 2);
}
static void p_fx_reverb(void)               /* the tail: SIZE its length, HI DAMP how soon its top has gone, LEVEL its height */
{
    const int frozen = fxs.v[OX_FX_FREEZE];
    const float tau = 14.0f + fxv(OX_FX_SIZE) * 110.0f, h = 10.0f + fxv(OX_FX_REVERB) * 66.0f;
    int32_t x, cx = PX0 + PW;
    char s[20];
    grid(8, 4);
    for (x = 0; x <= PW; x++) yv[x] = row((float)PY1 - 1.0f - h * (frozen ? 1.0f : fm_exp2f(-(float)x / tau)));
    under(yv, PW + 1, PX0, PY1 * 16 + 8, T.fill);
    for (x = 2; x < PW; x += 3) {           /* the reflections: uneven; the bright part of them falls faster */
        const uint32_t m = ((uint32_t)x + 7u) * ((uint32_t)x * 2654435761u >> 9 | 1u);
        const float n = (float)((m ^ m >> 11) & 255u) * (1.0f / 255.0f), d = frozen ? 1.0f : fm_exp2f(-(float)x * (0.3f + 2.0f * fxv(OX_FX_HIDAMP)) / tau);
        const int32_t t = (int32_t)(((float)(PY1 * 16) - (float)yv[x]) * (0.35f + 0.65f * n) * d * (1.0f / 16.0f));
        if (t > 0) fill(PX0 + x, PY1 - t, 1, t, T.rel);
    }
    curve(yv, PW + 1, PX0, 24, T.theme, 0);
    if (frozen) cx = chip(cx, PY0 - 4, "FROZEN", T.accent) - 4;
    if (ui.view == V_FX + 5u) {
        fx_text(put(s, "HP "), OX_FX_HIPASS);
        cx = chip(cx, PY0 - 4, s, T.dim) - 4;
        fx_text(put(s, "LP "), OX_FX_LOWPASS);
        chip(cx, PY0 - 4, s, T.dim);
    }
}
static void cell_fx(uint32_t c, uint32_t id)
{
    knob_t k = {.w = K_NONE, .label = ""};
    if (id != OX_NONE) {
        const uint32_t top = FX_TOP[id];
        k.w = top == 1u ? OX_W_SWITCH : top < 15u ? OX_W_CHOICE : OX_W_VALUE;
        k.n = (uint8_t)(k.w == OX_W_CHOICE ? top + 1u : 0u);
        k.idx = (uint8_t)(k.w == OX_W_VALUE ? 0u : fxs.v[id]);
        k.v = sweep(fxs.v[id], (int32_t)top);
        k.hot = (uint8_t)hot(c);
        k.off = (uint8_t)!fx_used(id);
        k.label = fx_label(id);
        fx_text(k.val, id);
    }
    band_cell(c, &k);
}
