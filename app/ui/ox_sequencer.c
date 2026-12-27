/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The sequencer's pages (SEQ), PLAY and REC. The track plays in seq/ox_seq (app.c's `seq`); its notes are in RAM until power-off.
 * Part of the unity build. Main loop only. */
#define SQ_MAGIC 0x3151584Fu                /* "OXQ1" */
static struct { uint32_t magic; uint8_t v[OX_SEQ_N]; } sqs;
static uint32_t sq_t0;                      /* when a setting changed last; 0: saved */
static const uint8_t SQ_LO[OX_SEQ_N] = {1}, SQ_TOP[OX_SEQ_N] = {MV_SEQ_MAXBAR, MV_SQQ_N - 1u, 1, MV_CKM_N - 1u, 127, 1};
#define SQ_ROOT OX_SEQ_N                    /* besides OX_SEQ_*: the track's own */
static const uint8_t SQ_PAGE[2][4] = {{OX_SEQ_LENGTH, OX_SEQ_QUANT, OX_SEQ_XPOSE, SQ_ROOT}, {OX_SEQ_CLICK, OX_SEQ_LEVEL, OX_SEQ_COUNT, OX_NONE}};
static const char *const SQ_TITLE[2] = {"SEQUENCER", "METRONOME"};
static const char *const SQ_LABEL[OX_SEQ_N + 1u] = {"LENGTH", "QUANT", "TRANSPOSE", "CLICK", "LEVEL", "COUNT IN", "ROOT"};

static void sq_load(void)
{
    uint32_t i;
    int ok = plat_store_load(OBJ_SEQ, &sqs, sizeof sqs) == (int)sizeof sqs && sqs.magic == SQ_MAGIC;
    for (i = 0; i < OX_SEQ_N; i++) if (sqs.v[i] < SQ_LO[i] || sqs.v[i] > SQ_TOP[i]) ok = 0;
    sqs.magic = SQ_MAGIC;
    for (i = 0; i < OX_SEQ_N; i++) if (ok) seq.set[i] = sqs.v[i]; else sqs.v[i] = seq.set[i];
}
static void sq_service(uint32_t now)
{
    if (!sq_t0 || since(sq_t0) < 4000u || sounding()) return;
    sq_t0 = plat_store_save(OBJ_SEQ, &sqs, sizeof sqs) == 0 ? 0u : now | 1u;
}
static uint32_t sq_id(uint32_t k) { return ui.view >= V_SEQ && ui.view < V_ARP ? SQ_PAGE[ui.view - V_SEQ][k & 3u] : OX_NONE; }

static char *note_name(char *b, uint32_t n)             /* 60: C4 */
{
    static const char *const NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    b = put(b, NAME[n % 12u]);
    if (n < 12u) return put(b, "-1");
    return num(b, n / 12u - 1u);
}
static void sq_text(char *b, uint32_t id)
{
    static const char *const QUANT[MV_SQQ_N] = {"OFF", "1/16", "1/8", "1/16T", "1/8T"}, *const CLICK[MV_CKM_N] = {"OFF", "REC", "ON"};
    const uint32_t v = id < OX_SEQ_N ? sqs.v[id] : seq.s.t[0].root;
    if (id == OX_SEQ_LENGTH) put(num(b, v), v == 1u ? " BAR" : " BARS");
    else if (id == OX_SEQ_QUANT) put(b, QUANT[v]);
    else if (id == OX_SEQ_CLICK) put(b, CLICK[v]);
    else if (id == OX_SEQ_COUNT) put(b, v ? "1 BAR" : "OFF");
    else if (id == OX_SEQ_XPOSE) put(b, v ? "ON" : "OFF");
    else if (id == OX_SEQ_LEVEL) put(num(b, (v * 200u + 127u) / 254u), "%");
    else if (v > 127u) put(b, "-");
    else note_name(b, v);
}
static void sq_turn(uint32_t k, int32_t e, int32_t fast)
{
    const uint32_t id = sq_id(k);
    char v[16];
    if (id == OX_NONE) return;
    if (id == SQ_ROOT) {
        const uint32_t r = seq.s.t[0].root;
        if (r <= 127u) seq.s.t[0].root = (uint8_t)clamp((int32_t)r + e, 0, 127);
        else message("ROOT: THE FIRST NOTE", "RECORDED");
    } else {
        const int32_t n = clamp(sqs.v[id] + (id == OX_SEQ_LEVEL ? e * fast : e), SQ_LO[id], SQ_TOP[id]);
        if (n != sqs.v[id]) { seq.set[id] = sqs.v[id] = (uint8_t)n; sq_t0 = plat_ms() | 1u; }
    }
    sq_text(v, id);
    say_knob(SQ_LABEL[id], v);
}

/* ---- the knobs it plays (seq/ox_motion): they move the patch in hand, so the pages and the web panel show them. What the patch had
 * is kept, and is back when it stops, before a SAVE, and before another patch: nothing of it is an edit */
static struct { uint16_t was[OX_NPARAM]; uint8_t have[OX_NPARAM], any; } mob;
static void mo_keep(uint32_t id, uint16_t was)
{
    if (mob.have[id]) return;
    mob.was[id] = was;
    mob.have[id] = mob.any = 1;
}
static void mo_rest(void)
{
    uint32_t i;
    if (!mob.any) return;
    for (i = 0; i < OX_NPARAM; i++) if (mob.have[i]) { patch.q[i] = mob.was[i]; mob.have[i] = 0; }
    mob.any = 0;
    patch_send();
}
static void turned(uint32_t id, uint16_t was)       /* a parameter, by hand: the panel's knob or the web panel's */
{
    if (seq.live && seq.armed) {            /* recorded */
        mo_keep(id, was);
        ox_motion_turn(&seq.mo, id, was, patch.q[id]);
        seq.mo.moved[id] = 0;
        patch_send();
        return;
    }
    if (seq.live) { seq.mo.mute[id] = 1; seq.mo.moved[id] = 0; }     /* it only plays: the hand has it until bar 1 */
    if (mob.have[id]) mob.was[id] = patch.q[id];
    edit();
}
static void mo_service(void)
{
    const int off = !seq.live || seq.clear || ui.test;
    uint32_t i, sent = 0;
    if (seq.mo.any_out) {
        seq.mo.any_out = 0;
        for (i = 0; i < OX_NPARAM; i++) {
            uint16_t v;
            if (!seq.mo.moved[i]) continue;
            seq.mo.moved[i] = 0;
            v = seq.mo.now[i];
            if (off || patch.q[i] == v) continue;
            mo_keep(i, patch.q[i]);
            patch.q[i] = v;
            sent = 1;
        }
    }
    if (sent) patch_send();
    if (!seq.live) mo_rest();
}
static int sq_empty(void) { return !seq.s.t[0].n && !seq.mo.n; }

/* ---- PLAY starts and stops. REC, let go within a second: recording on (from stopped: it starts) or off; held: CLEAR, once REC says yes */
static struct { uint32_t down, ask; } sqb;
static void sq_buttons(uint32_t down, uint32_t up)
{
    const uint32_t now = plat_ms(), rec = 1u << B_REC;
    if (down & ~rec || since(sqb.ask) > 3000u) sqb.ask = 0;
    if (down >> B_PLAY & 1u) {
        test_set(0);
        ox_seq_play(&seq, !seq.run);
        app_say(seq.run ? !sq_empty() ? "PLAY" : "PLAY: NOTHING RECORDED" : "STOP", 0);
    }
    if (down & rec) {
        if (sqb.ask) { seq.clear = 1; mo_rest(); sqb.ask = sqb.down = 0; app_say("TRACK CLEARED", 0); }
        else sqb.down = now | 1u;
    }
    if (sqb.down && since(sqb.down) >= 1000u) {
        sqb.down = 0;
        if (sq_empty()) app_say("THE TRACK IS EMPTY", 0);
        else { sqb.ask = now | 1u; app_say("CLEAR THE TRACK? REC: YES", 0); }
    }
    if (up & rec && sqb.down) {
        sqb.down = 0;
        test_set(0);
        ox_seq_arm(&seq, !seq.arm);
        app_say(seq.arm ? "RECORD" : "RECORD OFF", 0);
        if (seq.arm && !seq.run) { ox_seq_arm(&seq, 1); seq.ext = 0; seq.run = 1; }
    }
}
static uint32_t sq_lights(void)             /* PLAY green, red while it records; dark for the first eighth of each beat, REC with it */
{
    const int dark = seq.live ? seq.s.ticks % MV_SEQ_PPQN < MV_SEQ_PPQN / 8u : seq.counting && seq.count_at < seq.s.beat / 8u;
    return dark ? 0u : (!seq.run ? 0u : seq.arm ? 1u << B_PLAY : LED_PLAY_GREEN) | (seq.arm ? 1u << B_REC : 0u);
}

/* ---- the pictures */
static struct { uint16_t x; uint8_t w, note; } roll[MV_SEQ_NEV / 2u] PLAT_POOL;      /* the notes on the plot */
static uint32_t roll_n, roll_ver = ~0u, roll_len;
static uint8_t roll_lo, roll_hi;
static void roll_make(void)
{
    static mv_seq_ev_t ev[MV_SEQ_NEV] PLAT_POOL;
    const mv_seq_track_t *t = &seq.s.t[0];
    const uint32_t len = MV_SEQ_BAR * sqs.v[OX_SEQ_LENGTH], ver = seq.s.ver, n = t->n;
    uint32_t i, k;
    if (ver == roll_ver && len == roll_len) return;
    for (i = 0; i < n; i++) ev[i] = t->ev[i];
    __asm__ volatile("" ::: "memory");
    if (seq.s.ver != ver) return;           /* (the render wrote meanwhile: next time) */
    roll_ver = ver; roll_len = len; roll_n = 0; roll_lo = 127; roll_hi = 0;
    for (i = 0; i < n; i++) {
        const uint32_t note = ev[i].note & 127u, on = ev[i].tick;
        uint32_t w = 0;
        if (!ev[i].vel || ev[i].vel & MV_SEQ_PT || on >= len) continue;
        for (k = 1; k < n && !w; k++) {     /* its end: the next of that note, round the loop */
            const mv_seq_ev_t *e = &ev[(i + k) % n];
            if ((e->note & 127u) == note && !(e->vel & MV_SEQ_PT)) w = ((uint32_t)e->tick + len - on) % len;
        }
        if (!w) w = MV_SEQ_PPQN / 4u;       /* (held: not ended yet) */
        if (w > len - on) w = len - on;
        roll[roll_n].x = (uint16_t)(on * PW / len);
        w = w * PW / len;
        roll[roll_n].w = (uint8_t)(w < 2u ? 2u : w);
        roll[roll_n++].note = (uint8_t)note;
        if (note < roll_lo) roll_lo = (uint8_t)note;
        if (note > roll_hi) roll_hi = (uint8_t)note;
    }
}
static uint8_t lane[PW];                    /* 1: a knob moves there */
static uint32_t lane_ver = ~0u, lane_len;
static void lane_make(void)
{
    const uint32_t len = MV_SEQ_BAR * sqs.v[OX_SEQ_LENGTH], ver = seq.mo.ver, n = seq.mo.n;
    uint32_t i;
    if (ver == lane_ver && len == lane_len) return;
    lane_ver = ver; lane_len = len;         /* (written to meanwhile: ver is another, and the next pass does it again) */
    for (i = 0; i < PW; i++) lane[i] = 0;
    for (i = 0; i < n; i++) if (seq.mo.pt[i].tick < len) lane[(uint32_t)seq.mo.pt[i].tick * PW / len] = 1;
}
static void p_seq(void)
{
    const uint32_t bars = sqs.v[OX_SEQ_LENGTH], step = !roll_n && sq_empty() ? bars : bars > 16u ? 4u : bars > 8u ? 2u : 1u;
    const int32_t top = PY0 + 14, h = PY1 - top, x = seq.s.t[0].xpose;
    uint32_t i;
    int32_t cx = PX0 + PW;
    char s[24], *p;
    for (i = 0; i <= bars; i += step) fill(PX0 + (int32_t)(i * PW / bars), top, 1, h, i % 4u ? T.grid : T.line);
    if (roll_n) {
        const int32_t span = roll_hi - roll_lo < 11 ? 12 : roll_hi - roll_lo + 1, lo = (roll_hi + roll_lo + 1 - span) / 2, nh = h / span > 6 ? 6 : h / span < 2 ? 2 : h / span;
        for (i = 0; i < roll_n; i++)
            fill(PX0 + roll[i].x, PY1 - 1 - (roll[i].note - lo + 1) * (h - 2) / span, roll[i].w > 3u ? roll[i].w - 1 : roll[i].w, nh, T.theme);
        p = put(note_name(s, roll_lo), " - "); note_name(p, roll_hi);
        text(PX0, PY0 - 4, 90, &FONT_XS, s, T.dim, 0);
    } else if (sq_empty()) text(PX0 + PW / 2, top + h / 2 - 8, 200, &FONT_XS, seq.arm ? "PLAY SOMETHING" : "EMPTY: PRESS REC, THEN PLAY THE KEYS", T.dim, 1);
    for (i = 0; i < PW; i++) if (lane[i]) fill(PX0 + (int32_t)i, PY1 + 1, 1, 3, T.accent);
    if (seq.live) fill(PX0 + (int32_t)((uint32_t)seq.s.t[0].tick * PW / (roll_len ? roll_len : 1u)), top, 2, h, seq.armed ? T.warn : T.accent);
    if (seq.counting) cx = chip(cx, PY0 - 4, "COUNT", T.warn) - 4;
    else if (seq.arm) cx = chip(cx, PY0 - 4, seq.s.t[0].n + 2u > MV_SEQ_NEV || seq.mo.n >= OX_MO_N ? "FULL" : "REC", T.warn) - 4;
    else if (seq.run) cx = chip(cx, PY0 - 4, seq.ext ? "PLAY, MIDI" : "PLAY", T.accent) - 4;
    if (x) { s[0] = x < 0 ? '-' : '+'; num(s + 1, (uint32_t)(x < 0 ? -x : x)); chip(cx, PY0 - 4, s, T.theme); }
}
static void p_click(void)                   /* a bar of it */
{
    int32_t b, x;
    const int on = sqs.v[OX_SEQ_CLICK] != MV_CKM_OFF, now = seq.live ? (int)(seq.s.ticks / MV_SEQ_PPQN % 4u) : seq.counting ? 4 - seq.counting : -1;
    fill(PX0, 84, PW, 1, T.line);
    for (b = 0; b < 4; b++)
        for (x = 0; x < 26; x++) {
            const float y = fm_sinf((float)((b ? x : x * 8 / 5) % 12) * 0.5235988f) * fm_exp2f(-(float)x * 0.12f) * (6.0f + 36.0f * (float)sqs.v[OX_SEQ_LEVEL] * (1.0f / 127.0f));
            const int32_t t = (int32_t)(y < 0.0f ? -y : y);
            fill(PX0 + 14 + b * 52 + x, y < 0.0f ? 84 : 84 - t, 1, t + 1, !on ? T.line : b == now ? T.accent : T.theme);
        }
    text(PX0 + 2, PY0 - 4, PW, &FONT_XS, sqs.v[OX_SEQ_CLICK] == MV_CKM_ON ? "WHILE IT RUNS" : on ? "WHILE IT RECORDS" : "NEVER", T.dim, 0);
    if (seq.counting) chip(PX0 + PW, PY0 - 4, "COUNT", T.warn);
}
static void cell_sq(uint32_t c, uint32_t id)
{
    knob_t k = {.w = K_NONE, .label = ""};
    if (id != OX_NONE) {
        const int root = id == SQ_ROOT;
        const uint32_t v = root ? seq.s.t[0].root : sqs.v[id], top = root ? 127u : SQ_TOP[id], lo = root ? 0u : SQ_LO[id];
        k.w = top == 1u ? OX_W_SWITCH : top < 15u ? OX_W_CHOICE : OX_W_VALUE;
        k.n = (uint8_t)(k.w == OX_W_CHOICE ? top + 1u : 0u);
        k.idx = (uint8_t)(k.w == OX_W_VALUE ? 0u : v);
        k.v = v > top ? 0 : sweep((int32_t)(v - lo), (int32_t)(top - lo));
        k.hot = (uint8_t)hot(c);
        k.off = (uint8_t)(root ? !sqs.v[OX_SEQ_XPOSE] || v > 127u : id == OX_SEQ_LEVEL && !sqs.v[OX_SEQ_CLICK] && !sqs.v[OX_SEQ_COUNT]);
        k.label = SQ_LABEL[id];
        sq_text(k.val, id);
    }
    band_cell(c, &k);
}
