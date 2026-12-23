/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The arpeggiator's button and pages (ARP). It plays in seq/ox_arp (app.c's `arp`); its settings are for every patch, kept over a
 * power-off, on or off too. Part of the unity build. Main loop only. */
#define AR_MAGIC 0x3141584Fu                /* "OXA1" */
static struct { uint32_t magic; uint8_t v[MV_ARP_N]; } ars;
static uint32_t ar_t0;                      /* when a setting changed last; 0: saved */
static const uint8_t AR_PAGE[2][4] = {{MV_ARP_MODE, MV_ARP_RATE, MV_ARP_OCT, MV_ARP_GATE}, {MV_ARP_HOLD, MV_ARP_SWING, MV_ARP_CHANCE, MV_ARP_ORDER}};
static const char *const AR_TITLE[2] = {"ARPEGGIATOR", "HOLD, SWING"};
static const char *const AR_LABEL[MV_ARP_N] = {"ARP", "MODE", "RATE", "OCTAVE", "GATE", "SWING", "CHANCE", "HOLD", "ORDER"};

static void ar_load(void)
{
    uint32_t i;
    int ok = plat_store_load(OBJ_ARP, &ars, sizeof ars) == (int)sizeof ars && ars.magic == AR_MAGIC;
    for (i = 0; i < MV_ARP_N; i++) if (ars.v[i] < MV_ARP_MIN[i] || ars.v[i] > MV_ARP_MAX[i]) ok = 0;
    ars.magic = AR_MAGIC;
    for (i = 0; i < MV_ARP_N; i++) if (ok) arp.set[i] = ars.v[i]; else ars.v[i] = arp.set[i];
}
static void ar_service(uint32_t now)
{
    if (!ar_t0 || since(ar_t0) < 4000u || sounding()) return;
    ar_t0 = plat_store_save(OBJ_ARP, &ars, sizeof ars) == 0 ? 0u : now | 1u;
}
static void ar_put(uint32_t id, uint32_t v)
{
    if (v == ars.v[id]) return;
    arp.set[id] = ars.v[id] = (uint8_t)v;
    ar_t0 = plat_ms() | 1u;
}
static void arp_off(void) { ar_put(MV_ARP_ON, 0); }
static uint32_t ar_id(uint32_t k) { return ui.view >= V_ARP && ui.view < V_END ? AR_PAGE[ui.view - V_ARP][k & 3u] : OX_NONE; }

static void ar_text(char *b, uint32_t id)
{
    static const char *const MODE[MV_AM_N] = {"UP", "DOWN", "UP-DN", "RANDOM", "ORDER", "REPEAT", "DN-UP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD"};
    static const char *const RATE[MV_ARP_NRATE] = {"1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T", "1/2", "1 BAR", "2 BARS", "4 BARS"};
    const uint32_t v = ars.v[id];
    if (id == MV_ARP_MODE) put(b, MODE[v]);
    else if (id == MV_ARP_RATE) put(b, RATE[v]);
    else if (id == MV_ARP_ORDER) put(b, v ? "PLAYED" : "NOTE");
    else if (id == MV_ARP_OCT || id == MV_ARP_SWING) num(b, v);
    else if (id == MV_ARP_GATE || id == MV_ARP_CHANCE) put(num(b, ((id == MV_ARP_CHANCE ? v + 1u : v) * 100u + 64u) >> 7), "%");
    else put(b, v ? "ON" : "OFF");
}
static void ar_turn(uint32_t k, int32_t e, int32_t fast)
{
    const uint32_t id = ar_id(k);
    char v[16];
    if (id == OX_NONE) return;
    ar_put(id, (uint32_t)clamp(ars.v[id] + (MV_ARP_MAX[id] >= 100u ? e * fast : e), MV_ARP_MIN[id], MV_ARP_MAX[id]));
    ar_text(v, id);
    say_knob(AR_LABEL[id], v);
}

/* ---- ARP, let go within half a second: on or off; held: its pages, held again the next */
static void section(uint32_t s);
static void ar_button(uint32_t down, uint32_t up)
{
    static uint32_t t;                      /* since when it is down; 0: not, or done */
    if (down >> B_ARP & 1u) {
        t = plat_ms() | 1u;
        if (ui.view == V_SAVE) { view_set(V_HOME); t = 0; }     /* (SAVE's way out) */
    }
    if (t && since(t) >= 500u) { t = 0; section(OX_S_ARP); }
    if (up >> B_ARP & 1u && t) {
        t = 0;
        test_set(0);
        ar_put(MV_ARP_ON, !ars.v[MV_ARP_ON]);
        app_say(ars.v[MV_ARP_ON] ? "ARP ON" : "ARP OFF", 0);
    }
}

/* ---- the picture: sixteen steps as the arp itself plays them, of E C G pressed in that order. What CHANCE may leave out is dim */
static void p_arp(void)
{
    static const uint8_t KEY[3] = {64, 60, 67};
    enum { BEAT = 960 };
    struct { uint16_t on, off; uint8_t note; } d[64];
    const int on = ars.v[MV_ARP_ON] != 0u, top = PY0 + 14, h = PY1 - top;
    uint8_t set[MV_ARP_N];
    uint16_t ev[MV_ARP_EVMAX];
    mv_arp_t a;
    uint32_t i, k, t, n = 0, ne, rnd = 0x9E37u, step = 0, dim = 0;
    int32_t lo = 127, hi = 0, span, nh;
    for (i = 0; i < MV_ARP_N; i++) set[i] = ars.v[i];
    set[MV_ARP_RATE] = 0; set[MV_ARP_CHANCE] = 127; set[MV_ARP_HOLD] = 0;
    mv_arp_init(&a);
    for (i = 0; i < 3u; i++) mv_arp_key(&a, set, KEY[i], 1);
    for (t = 0; t < 16u * BEAT; t += 8u) {
        ne = mv_arp_tick(&a, set, 8u, BEAT, ev);
        for (i = 0; i < ne; i++) {
            const uint32_t note = ev[i] >> 7 & 127u;
            if (ev[i] >> 15) { if (n < 64u) { d[n].on = d[n].off = (uint16_t)t; d[n++].note = (uint8_t)note; } }
            else for (k = n; k-- > 0u;) if (d[k].note == note) { d[k].off = (uint16_t)t; break; }
        }
    }
    for (i = 0; i < n; i++) { if (d[i].note < lo) lo = d[i].note; if (d[i].note > hi) hi = d[i].note; if (d[i].off == d[i].on) d[i].off = 16u * BEAT - 8u; }
    span = hi - lo + 1 < 12 ? 12 : hi - lo + 1;
    nh = h / span > 5 ? 5 : h / span < 3 ? 3 : h / span;
    for (i = 0; i <= 16u; i++) fill(PX0 + (int32_t)(i * PW / 16u), top, 1, h, i % 4u ? T.grid : T.line);
    for (i = 0; i < n; i++) {
        const int32_t x = PX0 + (int32_t)((uint32_t)d[i].on * PW / (16u * BEAT)), w = (int32_t)((uint32_t)(d[i].off - d[i].on) * PW / (16u * BEAT));
        if (!i || d[i].on != step) { step = d[i].on; rnd = rnd * 1103515245u + 12345u; dim = (rnd >> 16 & 127u) > ars.v[MV_ARP_CHANCE]; }
        fill(x + 1, PY1 - 1 - nh - (d[i].note - lo) * (h - nh - 2) / (span - 1), w < 3 ? 2 : w - 1, nh, !on ? T.dim : dim ? mix565(T.surf, T.theme, 6u) : T.theme);
    }
    text(PX0 + 2, PY0 - 4, 90, &FONT_XS, "E, C, G HELD", T.dim, 0);
    chip(PX0 + PW, PY0 - 4, on ? "ARP ON" : "ARP OFF", on ? T.accent : T.dim);
}
static void cell_ar(uint32_t c, uint32_t id)
{
    knob_t k = {.w = K_NONE, .label = ""};
    if (id != OX_NONE) {
        const uint32_t v = ars.v[id], top = MV_ARP_MAX[id], lo = MV_ARP_MIN[id];
        k.w = top == 1u ? OX_W_SWITCH : top < 15u ? OX_W_CHOICE : OX_W_VALUE;
        k.n = (uint8_t)(k.w == OX_W_CHOICE ? top - lo + 1u : 0u);
        k.idx = (uint8_t)(k.w == OX_W_VALUE ? 0u : v - lo);
        k.v = sweep((int32_t)(v - lo), (int32_t)(top - lo));
        k.hot = (uint8_t)hot(c);
        k.off = (uint8_t)(ars.v[MV_ARP_MODE] == MV_AM_REPEAT && (id == MV_ARP_OCT || id == MV_ARP_ORDER));      /* (one note) */
        k.label = AR_LABEL[id];
        ar_text(k.val, id);
    }
    band_cell(c, &k);
}
