/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* OB-X FM-1. This file is the sound (the render, on two cores, and what the main loop hands it) and the platform's calls; the
 * player's side is in ui/, included here (fm1-base's unity build: gfx.c, announce.c in scope):
 *   ui/ox_pages     the parameters' pages, names and values (a unit of its own, no FM-1 code)
 *   ui/ox_draw.c    the screen's parts      ui/ox_state.c    settings, program, banks, views
 *   ui/ox_graph.c   the pages' pictures     ui/ox_screens.c  the views drawn
 *   ui/ox_effects.c the effects' pages
 *   ui/ox_sequencer.c  the sequencer's pages, PLAY, REC
 *   ui/ox_splash.c     the first screen     ui/ox_news.c   what's new, once after an update
 *   ui/ox_arpeggio.c   the arpeggiator's pages and button
 *   ui/ox_library.c the library page's transfers  ui/ox_input.c  keys, buttons, knobs
 *   ui/ox_link.c    the live link with the web panel      ui/ox_remote.c   the CPU's figures by USB
 * web.c: the browser's simulator only.
 * What plays what: README.md. */
#include "ox_arp.h"
#include "ox_clock.h"
#include "ox_factory.h"
#include "ox_fx.h"
#include "ox_limit.h"
#include "ox_pages.h"
#include "ox_prog.h"
#include "ox_seq.h"
#include "ox_synth.h"

#define BUDGET 139320u                  /* plat_ticks24 in a block: 256 / 44100 s at 24 MHz */
#define LATEST (BUDGET - BUDGET / 8u)   /* no voice is begun after this, less what the effects take */
#define LOUD 2.0f                       /* OB-Xf's level to ours: + 6 dB, the limiter above it */
#define CEILING 0.94f
#define METER_BLOCKS 172u               /* a second */

/* ------------------------------------------------------------------ sound --- */
/* the main loop to the render: notes in a ring, a patch whole */
enum { NOTE_START = 1, NOTE_END, NOTES_END };
#define NOTE_RING 64u
static uint32_t note_ring[NOTE_RING];
static volatile uint32_t ring_in, ring_out;
static ox_patch_t patch;                /* the main loop's */
static ox_patch_t patch_new;            /* handed over while patch_go is 1 */
static volatile uint32_t patch_go;
static volatile uint32_t uni_max;       /* 0: as the patch says */

static ox_synth_t synth PLAT_POOL;
static float half[2][2u * APP_BLOCK] PLAT_POOL;    /* each core's own mix */
static ox_limit_t limiter PLAT_POOL;
static ox_seq_t seq PLAT_POOL;
static ox_arp_t arp PLAT_POOL;
static uint32_t block_t0;
static volatile uint32_t cpu_avg, cpu_peak, now_voices, now_left, now_limit;   /* the meter: 0.1 %; voices; left out; 1 limiting */
static volatile uint32_t load_top, peak_held;    /* the dearest block since the screen took it; and since peak_reset, 0.1 % */
static volatile uint32_t peak_wait;     /* blocks left out of it (a patch and a chord starting) */
static int two_cores;
/* the effects: the main loop's settings, handed over as a patch is; what they cost, the dearest block lately */
static ox_fx_set_t fx_new;
static volatile uint32_t fx_go, fx_ticks, fx_tail;
/* the tempo: the TEMPO setting's until a MIDI clock comes in, then the clock's, kept when it stops until TEMPO is turned */
static ox_clock_t midi_clock;
static volatile float bpm_now = 120.0f;
static volatile uint32_t tempo_new;     /* a TEMPO to take, 0 none */
static volatile uint32_t clock_int, clock_on;
static volatile uint32_t midi_ch;       /* 0: all, else 1 .. 16 */
static volatile uint32_t midi_pc;       /* a program change: 1 << 31 | bank << 8 | slot */
static volatile uint32_t last_vel;      /* a key's or MIDI's, for the screen */
/* HOME's scope: 220 points, every other frame, from a rising zero crossing; the main loop takes them and sets scope_n to 0 */
#define SCOPE_N 220u
static int16_t scope[SCOPE_N] PLAT_POOL;
static volatile uint32_t scope_n;

static void tempo_set(uint32_t bpm) { tempo_new = bpm; }
static uint32_t bpm10(void) { return tempo_new ? tempo_new * 10u : (uint32_t)(int32_t)(bpm_now * 10.0f + 0.5f); }
static uint32_t load_take(void) { const uint32_t t = load_top; load_top = 0; return t / (BUDGET / 100u); }
static void peak_reset(void) { peak_wait = METER_BLOCKS / 2u; peak_held = 0; }

static void send(uint32_t kind, uint32_t note, uint32_t vel)
{
    const uint32_t i = ring_in;
    if (i - ring_out >= NOTE_RING) return;
    note_ring[i % NOTE_RING] = kind << 16 | note << 8 | vel;
    ring_in = i + 1u;                   /* (one core: the render sees the entry before the count) */
}
static void patch_send_as(const ox_patch_t *p)
{
    patch_go = 0;                       /* the render may come at any point: it takes none while this one is written */
    __asm__ volatile("" ::: "memory");
    patch_new = *p;
    __asm__ volatile("" ::: "memory");
    patch_go = 1;
}
static void fx_send(const ox_fx_set_t *s)
{
    fx_go = 0;
    __asm__ volatile("" ::: "memory");
    fx_new = *s;
    __asm__ volatile("" ::: "memory");
    fx_go = 1;
}
static int sounding(void) { return now_voices || fx_tail || seq.run || seq.live || ox_arp_busy(&arp); }     /* no time to write the flash */
static void patch_send(void) { patch_send_as(&patch); }

static int late(void) { return plat_ticks24() - block_t0 > LATEST - fx_ticks; }
static uint32_t from;                   /* the frame the piece being rendered starts at */
static void second(uint32_t of) { ox_synth_share(&synth, 1u, of, half[1] + 2u * from, late); }
/* a key, the panel's or MIDI's: the sequencer has it first (it records it, or it is TRANSPOSE's), then the arpeggiator, then the voices */
static void sound(uint32_t note, uint32_t vel) { if (vel) ox_synth_on(&synth, note, (float)vel * (1.0f / 127.0f)); else ox_synth_off(&synth, note); }
static void key(uint32_t note, uint32_t vel) { if (!ox_seq_key(&seq, note, vel) && !ox_arp_key(&arp, note, vel != 0u)) sound(note, vel); }
static void keys_end(void) { ox_arp_clear(&arp); ox_synth_release(&synth); }

/* when a MIDI message landed, and now: 24 MHz. (The simulator's plat_ticks24 is the computer's own clock: its script's instead) */
#ifdef PLAT_HOST
static uint32_t landed(void) { return plat_ms() * 24000u; }
static uint32_t ticks(void) { return plat_ms() * 24000u; }
#else
static uint32_t landed(void) { return plat_midi_in_t24(); }
static uint32_t ticks(void) { return plat_ticks24(); }
#endif
/* the pedals and wheels, MIDI's: heard at once and, as the panel's knobs are, recorded; the sequencer plays them back from here */
enum { CTL_WHEEL = OX_NPARAM, CTL_BEND, CTL_PEDAL, CTL_END };
_Static_assert(CTL_END <= OX_MO_IDS, "the motion's ids");
static uint16_t ctl_hand[3] = {0, 8192u, 0};    /* as the player has them */
static uint8_t ctl_played;                      /* the sequencer moved one: back to the player's when it stops */
static void ctl(uint32_t id, uint32_t v)
{
    const int32_t b = (int32_t)v - 8192;
    if (id == CTL_WHEEL) ox_synth_wheel(&synth, (float)v * (1.0f / 127.0f));
    else if (id == CTL_BEND) ox_synth_bend(&synth, (float)b * (b > 0 ? 1.0f / 8191.0f : 1.0f / 8192.0f));
    else ox_synth_pedal(&synth, v != 0u);
}
static void ctl_in(uint32_t id, uint32_t v)
{
    uint16_t *const h = &ctl_hand[id - CTL_WHEEL];
    if (seq.live && seq.armed) ox_motion_turn(&seq.mo, id, *h, v);
    else if (seq.live) seq.mo.mute[id] = 1;
    *h = (uint16_t)v;
    ctl(id, v);
}
static void ctl_play(int back)                  /* what the sequencer has for them now; back: it stopped, or was cleared */
{
    uint32_t id;
    for (id = CTL_WHEEL; id < CTL_END; id++) {
        if (seq.mo.moved[id]) { seq.mo.moved[id] = 0; ctl(id, seq.mo.now[id]); ctl_played = 1; }
        if (back && ctl_played) ctl(id, ctl_hand[id - CTL_WHEEL]);
    }
    if (back) ctl_played = 0;
}
static void usb_gone(void)                  /* the USB session ended (a controller unplugged, GLOBAL 3): nothing it held stays */
{
    if (ctl_hand[CTL_BEND - CTL_WHEEL] != 8192u) ctl_in(CTL_BEND, 8192u);
    if (ctl_hand[0]) ctl_in(CTL_WHEEL, 0);
    if (ctl_hand[CTL_PEDAL - CTL_WHEEL]) ctl_in(CTL_PEDAL, 0);
    keys_end();
}
static void midi_in(void)
{
    static uint8_t bank;                    /* CC 0: 0 .. 4 the factory's, 5 .. 12 the user's */
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        const uint32_t all = pkt >> 8 & 0xFFu, st = all & 0xF0u, d1 = pkt >> 16 & 0x7Fu, d2 = pkt >> 24 & 0x7Fu, ch = midi_ch;
        if (all == 0xF8u) { ox_clock_tick(&midi_clock, landed()); ox_seq_pulse(&seq); continue; }
        if (all == 0xFAu && !clock_int) ox_arp_restart(&arp);
        if (all >= 0xFAu && all <= 0xFCu && !clock_int) ox_seq_ext(&seq, all != 0xFCu);    /* START, CONTINUE (from bar 1 too), STOP */
        if (st == 0xF0u || (ch && (pkt >> 8 & 15u) != ch - 1u)) continue;
        if (st == 0x90u && d2) { key(d1, d2); last_vel = d2; }
        else if (st == 0x80u || st == 0x90u) key(d1, 0);
        else if (st == 0xC0u) midi_pc = 1u << 31 | (uint32_t)bank << 8 | d1;
        else if (st == 0xE0u) ctl_in(CTL_BEND, d2 << 7 | d1);
        else if (st != 0xB0u) continue;
        else if (d1 == 0u) bank = (uint8_t)d2;
        else if (d1 == 1u) ctl_in(CTL_WHEEL, d2);
        else if (d1 == 64u) ctl_in(CTL_PEDAL, d2 >= 64u);
        else if (d1 == 120u) app_panic();
        else if (d1 == 123u) keys_end();
    }
    if (plat_usb_lost()) usb_gone();        /* (after its last messages) */
}
static void tempo_in(void)
{
    const float ext = ox_clock_bpm(&midi_clock, ticks());
    float bpm = bpm_now;
    clock_on = !clock_int && ext > 0.0f;
    if (seq.ext && seq.pulse && !midi_clock.n) seq.ext = 0;     /* (the clock is gone without a STOP: on by itself) */
    if (tempo_new) { bpm = (float)tempo_new; bpm_now = bpm; tempo_new = 0; }
    if (clock_on) bpm = ext;
    bpm_now = bpm;
    if (bpm != synth.bpm) { ox_synth_tempo(&synth, bpm); ox_fx_tempo(bpm); }
}
static void main_in(void)
{
    if (patch_go) {
        ox_synth_patch(&synth, &patch_new);
        patch_go = 0;
    }
    if (fx_go) {
        const int was = ox_fx_on();
        ox_fx_set(&fx_new);
        fx_go = 0;
        if (!was && ox_fx_on()) fx_ticks = BUDGET / 5u;         /* (not known yet) */
    }
    if (synth.uni_max != uni_max) ox_synth_uni_max(&synth, uni_max);
    while (ring_out != ring_in) {
        const uint32_t e = note_ring[ring_out % NOTE_RING], note = e >> 8 & 0x7Fu;
        ring_out++;
        if (e >> 16 == NOTE_START) key(note, e & 0x7Fu);
        else if (e >> 16 == NOTE_END) key(note, 0);
        else keys_end();
    }
}

/* frames from .. from + n of the block, on one core or two; the voices sounding */
static uint32_t render(uint32_t n, uint32_t of)
{
    const uint32_t voices = ox_synth_begin(&synth, n);
    const int on2 = of == 2u && voices > 1u && plat_cpu2_on() && plat_cpu2_run(second, of);
    ox_synth_share(&synth, 0u, of, half[0] + 2u * from, late);
    if (of == 2u && (!on2 || plat_cpu2_wait() != 0))
        second(of);
    return voices;
}
static void effects(float *mix, uint32_t n)
{
    uint32_t t;
    if (ox_fx_on()) {
        t = plat_ticks24();
        ox_fx_run(mix, n, CEILING);
        t = plat_ticks24() - t;
        fx_ticks = t >= fx_ticks ? t < BUDGET / 2u ? t : BUDGET / 2u : fx_ticks - (fx_ticks - t) / 64u;
    } else fx_ticks = 0;
    fx_tail = (uint32_t)ox_fx_tail();
}
static void meter(uint32_t ticks)
{
    static uint32_t n, sum, peak;
    sum += ticks >> 4;
    if (ticks > peak) peak = ticks;
    if (ticks > load_top) load_top = ticks;
    if (peak_wait) peak_wait--;
    else if (ticks * 10u / (BUDGET / 100u) > peak_held) peak_held = ticks * 10u / (BUDGET / 100u);
    if (++n < METER_BLOCKS) return;
    cpu_avg = (sum / n << 4) * 10u / (BUDGET / 100u);
    cpu_peak = peak * 10u / (BUDGET / 100u);
    n = sum = peak = 0;
}

static void scope_in(const float *mix, uint32_t n)
{
    static float was;
    static uint32_t tries;
    uint32_t i, k = scope_n;
    if (k >= SCOPE_N) return;               /* (whole: the main loop has not taken it yet) */
    for (i = 0; i < n && k < SCOPE_N; i += 2u) {
        const float x = mix[2u * i] + mix[2u * i + 1u];
        if (!k && !(was <= 0.0f && x > 0.0f) && ++tries < 1024u) { was = x; continue; }    /* (no crossing in 46 ms: as it is) */
        was = x;
        tries = 0;
        scope[k++] = (int16_t)(x * 16000.0f);
    }
    scope_n = k;
}

/* what the sequencer and the arpeggiator play at frame `at`; -> the frame of their next, or n */
static uint32_t play(const ox_seq_ev_t *ev, uint32_t evs, uint32_t *k, uint32_t at, uint32_t n)
{
    for (; *k < evs && ev[*k].at <= at; ++*k) sound(ev[*k].note, ev[*k].vel);
    return *k < evs ? ev[*k].at : n;
}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float gain;
    const float target = (float)master_q12 * (8388607.0f / 4096.0f);
    float *mix = half[0];
    const uint32_t of = two_cores ? 2u : 1u;
    uint32_t i, beat, t0, ks = 0, ka = 0, seqs, arps, voices = 0;
    int emptied;
    block_t0 = plat_ticks24();
    if (ox_arp_switch(&arp)) ox_synth_release(&synth);
    play(arp.ev, arp.n, &ka, 0, n);
    main_in();
    midi_in();
    tempo_in();
    beat = (uint32_t)(44100.0f * 60.0f / bpm_now + 0.5f);
    t0 = seq.live ? seq.s.ticks : 0u;
    emptied = seq.clear;
    seqs = ox_seq_ahead(&seq, beat, n);
    ctl_play(!seq.live || emptied);
    if (seq.lost) ox_synth_release(&synth);
    if (seq.live && seq.s.ticks && (!t0 || seq.s.ticks < t0)) ox_arp_restart(&arp);     /* (the sequencer's bar 1: the arpeggio's too) */
    arps = ox_arp_ahead(&arp, beat, n);
    for (from = ka = 0; from < n; from = i) {       /* the block whole, or in pieces, from one of their notes to the next */
        const uint32_t s = play(seq.ev, seqs, &ks, from, n), a = play(arp.ev, arps, &ka, from, n);
        uint32_t v;
        i = s < a ? s : a;
        v = render(i - from, of);
        if (v > voices) voices = v;
    }
    for (i = 0; i < 2u * n; i++)
        mix[i] = (mix[i] + (of == 2u ? half[1][i] : 0.0f)) * LOUD;
    ox_limit_run(&limiter, mix, n, CEILING);
    effects(mix, n);
    ox_seq_click(&seq, mix, n);
    scope_in(mix, n);
    for (i = 0; i < n; i++) {
        gain += (target - gain) * 0.004f;
        lr[2u * i] = (int32_t)(mix[2u * i] * gain);
        lr[2u * i + 1u] = (int32_t)(mix[2u * i + 1u] * gain);
    }
    now_voices = voices;
    now_left = synth.left_out[0] + synth.left_out[1];
    now_limit = limiter.gain < 0.99f;
    meter(plat_ticks24() - block_t0);
}
void app_panic(void) { ox_arp_clear(&arp); ox_synth_panic(&synth); }


/* ----------------------------------------------------------------- the player --- */
static float lfo_phase(uint32_t two)        /* 0 .. 1, for the screen: LFO 1; LFO 2 of the first voice that sounds */
{
    uint32_t i;
    if (!two) return synth.lfo1.ph;
    for (i = 0; i < OX_VOICES; i++)
        if (synth.voice[i].sounding) return synth.voice[i].lfo.ph;
    return 0.0f;
}
#include "ui/ox_draw.c"
static int hot_in(uint32_t a, uint32_t b);
#include "ui/ox_graph.c"
#include "ui/ox_state.c"
#include "ui/ox_usb.c"
#include "ui/ox_effects.c"
#include "ui/ox_sequencer.c"
#include "ui/ox_arpeggio.c"
#include "ui/ox_screens.c"
#include "ui/ox_input.c"
#include "ui/ox_splash.c"
#include "ui/ox_news.c"
#include "ui/ox_library.c"
#include "ui/ox_link.c"
#include "ui/ox_remote.c"

void app_init(void)
{
    ox_synth_init(&synth, 0x0B5Fu);
    ox_limit_init(&limiter);
    ox_fx_init();
    ox_seq_init(&seq);
    ox_arp_init(&arp);
    ox_clock_init(&midi_clock, 24000000u);
    ox_prog_init(&prog, &PROG_IO);
    splash_boot = 1;
    set_load();
    fx_load();
    sq_load();
    ar_load();
    tempo_set(set.tempo);
    clock_int = set.clock_int;
    midi_ch = set.midi_ch;
    uni_max = UNI_MAX[set.uni];
    ox_prog_get(&prog, set.bank, set.slot, &patch);
    br_follow();
    patch_send();
    two_cores = plat_cpu2_set(1) == 0;
}
void app_ui_init(void)
{
    touch_on(1);
    touch_curve(set.vel_curve);
    splash_hold();
    theme_set(set.theme);
    ui.fresh = 1;
}
void app_input_only(void) { input(); mo_service(); }
void app_frame(void)
{
    static uint32_t t, n;
    const uint32_t now = plat_ms();
    n++;
    if (now - t >= 1000u) { loops = n * 1000u / (now - t); n = 0; t = now; }
    input();
    usb_service();
    mo_service();
    if (ann_on() && ann_where()) view_say();
    ann_tick(now);
    set_service(now);
    fx_service(now);
    sq_service(now);
    ar_service(now);
    lib_service();
    link_service(now);
    if (!splash_on()) draw();
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    static const char *const PATCH[] = {"cutoff", "pitch1", "amount"};
    static const uint8_t ID[] = {OX_P_FILTER_CUTOFF, OX_P_OSC1_PITCH, OX_P_FILTER_ENV_AMOUNT};
    uint32_t i;
    for (i = 0; i < 3u; i++) if (!strcmp(what, PATCH[i])) { *got = patch.q[ID[i]]; return 1; }
    if (!strcmp(what, "voices")) *got = (int)now_voices;
    else if (!strcmp(what, "left")) *got = (int)now_left;
    else if (!strcmp(what, "bank")) *got = set.bank;
    else if (!strcmp(what, "slot")) *got = set.slot;
    else if (!strcmp(what, "edited")) *got = ui.edited;
    else if (!strcmp(what, "view")) *got = (int)ui.view;
    else if (!strcmp(what, "test")) *got = ui.test;
    else if (!strcmp(what, "news")) *got = news_on() ? set.news + 1 : 0;
    else if (!strcmp(what, "banks")) *got = ui.banks;
    else if (!strcmp(what, "unimax")) *got = (int)uni_max;
    else if (!strcmp(what, "octave")) *got = (int)in.octave;
    else if (!strcmp(what, "bpm")) *got = (int)(bpm_now + 0.5f);
    else if (!strcmp(what, "clock")) *got = (int)clock_on;
    else if (!strcmp(what, "favs")) {
        uint32_t b, s;
        for (b = 0, *got = 0; b < OX_BANKS; b++) for (s = 0; s < ox_prog_slots(b); s++) *got += starred(b, s);
    }
    else if (!strcmp(what, "fx")) *got = ox_fx_on();
    else if (!strcmp(what, "tail")) *got = (int)fx_tail;
    else if (!strcmp(what, "chorus")) *got = fxs.v[OX_FX_CHORUS];
    else if (!strcmp(what, "delay")) *got = fxs.v[OX_FX_DELAY];
    else if (!strcmp(what, "delayms")) { uint32_t ms[2]; fx_times(ms); *got = (int)ms[0]; }
    else if (!strcmp(what, "reverb")) *got = fxs.v[OX_FX_REVERB];
    else if (!strcmp(what, "freeze")) *got = fxs.v[OX_FX_FREEZE];
    else if (!strcmp(what, "fxall")) *got = fxs.v[FX_ON];
    else if (!strcmp(what, "seqrun")) *got = seq.live;
    else if (!strcmp(what, "seqarm")) *got = seq.arm;
    else if (!strcmp(what, "seqcount")) *got = seq.counting;
    else if (!strcmp(what, "seqevents")) *got = seq.s.t[0].n;
    else if (!strcmp(what, "seqmoves")) *got = seq.mo.n;
    else if (!strcmp(what, "splash")) *got = splash_on();
    else if (!strcmp(what, "playled")) *got = in.lit >> B_PLAY & 1u ? 2 : in.lit & LED_PLAY_GREEN ? 1 : 0;      /* 1 green, 2 red */
    else if (!strcmp(what, "octled")) *got = (int)(in.lit >> B_OCTUP & 1u) - (int)(in.lit >> B_OCTDN & 1u);
    else if (!strcmp(what, "listtop")) *got = (int)br_top;
    else if (!strcmp(what, "bend")) *got = (int)ctl_hand[CTL_BEND - CTL_WHEEL];
    else if (!strcmp(what, "pedal")) *got = (int)ctl_hand[CTL_PEDAL - CTL_WHEEL];
    else if (!strcmp(what, "wheel")) *got = (int)(synth.wheel_to * 127.0f + 0.5f);
    else if (!strcmp(what, "seqtick")) *got = (int)seq.s.ticks;
    else if (!strcmp(what, "seqshift")) *got = seq.s.t[0].xpose;
    else if (!strcmp(what, "seqroot")) *got = seq.s.t[0].root;
    else if (!strcmp(what, "seqlen")) *got = seq.set[OX_SEQ_LENGTH];
    else if (!strcmp(what, "arp")) *got = arp.live;
    else if (!strcmp(what, "arpheld")) *got = arp.a.nheld;
    else if (!strcmp(what, "arpnote")) *got = arp.a.note;
    else if (!strcmp(what, "arpsteps")) *got = (int)arp.a.idx + 1;
    else if (!strcmp(what, "arpmode")) *got = arp.set[MV_ARP_MODE];
    else if (!strcmp(what, "arphold")) *got = arp.set[MV_ARP_HOLD];
    else if (!strcmp(what, "source")) *got = set.br_src;
    else if (!strcmp(what, "category")) *got = set.br_cat;
    else if (!strcmp(what, "listed")) *got = (int)br_n;
    else if (!strcmp(what, "over")) *got = br_over();
    else if (!strcmp(what, "back")) *got = ui.br_side;
    else if (!strcmp(what, "home1")) *got = patch.home[0];
    else if (!strcmp(what, "unsaved")) *got = set_t0 || fx_t0 || sq_t0 || ar_t0;
    else return 0;
    return 1;
}
#endif
