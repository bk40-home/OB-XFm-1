/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The panel: keys, buttons and knobs to the state. Main loop only. */
static const uint8_t SECTION_BTN[OX_NSECTIONS] = {B_LFO, B_EDIT, B_ENV, B_SEL, B_GLO, B_FX, B_SEQ, B_ARP};
static struct {
    uint32_t keys, btn;
    int32_t octave;
    uint32_t lit;                           /* the buttons' lights, LED_PLAY_GREEN too */
    uint8_t note[NKEYS];                    /* what each held key plays (the octave may move meanwhile) */
} in;

static void notes(uint32_t keys)
{
    const uint32_t ch = set.midi_ch ? set.midi_ch - 1u : 0u;
    uint32_t k;
    for (k = 0; k < NKEYS; k++) {
        const uint32_t bit = 1u << k;
        if (keys & ~in.keys & bit) {
            const uint32_t t = touch_vel(k), v = t ? t : 1u, note = (uint32_t)(53 + (int32_t)k + 12 * in.octave);
            in.note[k] = (uint8_t)note;
            last_vel = v;
            send(NOTE_START, note, v);
            plat_midi_send(0x09u | (0x90u | ch) << 8 | note << 16 | v << 24, TO_USB | TO_BLE);
        } else if (~keys & in.keys & bit) {
            send(NOTE_END, in.note[k], 0u);
            plat_midi_send(0x08u | (0x80u | ch) << 8 | (uint32_t)in.note[k] << 16, TO_USB | TO_BLE);
        }
    }
    in.keys = keys;
}

static void browse(int32_t by, int skip)    /* the list's cursor, round; the patch under it plays. skip: over empty slots */
{
    const int32_t n = (int32_t)br_n, d = by < 0 ? -1 : 1;
    int32_t i = ui.br_pos, tries;
    uint32_t b = 0, s = 0;
    if (!n) return;
    for (; by; by -= d)
        for (tries = n; tries; tries--) {
            i = i < 0 ? (d > 0 ? 0 : n - 1) : (i + d + n) % n;
            if (br_at(i, &b, &s) && (!skip || ox_prog_rec(&prog, b, s))) break;
        }
    if (skip && !ox_prog_rec(&prog, b, s)) { app_say("NO PATCHES IN THIS BANK", 0); return; }
    br_keep();
    ui.br_pos = i;
    ui.msg_t = 0;                           /* (what the foot said was of the patch before) */
    load(b, s);
}
static void program(int32_t by)             /* PRESET: the list's next, on every view; on another than its own it shows for 2 s */
{
    if (ui.view == V_BANK) { browse(by, 0); return; }
    if (!br_over()) br_make();
    browse(by, 1);
    ui.br_over = plat_ms() | 1u;
}

static int32_t step(int32_t v, int32_t e, int32_t lo, int32_t hi) { return clamp(v + e, lo, hi); }
static void knob(uint32_t k, int32_t e, int fine)
{
    const uint32_t id = ui.view == V_KNOBS ? OX_NONE : knob_id(k), rest = k == ui.col && ui.col_t ? since(ui.col_t) : 1000u;
    const uint16_t was = id != OX_NONE ? patch.q[id] : 0u;
    char v[OX_TEXT + 4];
    ui.col = k;
    ui.col_t = plat_ms() | 1u;
    if (id != OX_NONE) {                    /* a parameter: a page's, or HOME's */
        if (!fine && ox_param[id].steps == 4000u) e *= rest < 35u ? 3 : rest < 70u ? 2 : 1;    /* (turned fast: further) */
        if (ox_turn(&patch, id, e, fine)) turned(id, was);
        ox_text(v, &patch, id);
        say_knob(ox_name[id], v);
        return;
    }
    if (ui.view >= V_FX) { (ui.view >= V_ARP ? ar_turn : ui.view >= V_SEQ ? sq_turn : fx_turn)(k, e, fine ? 1 : rest < 35u ? 3 : rest < 70u ? 2 : 1); return; }
    switch (ui.view) {
    case V_KNOBS: {
        const int32_t n = step(ox_place(patch.home[k]), e, -1, OX_NPARAM - 2);
        patch.home[k] = n < 0 ? OX_HOME_NONE : (uint8_t)ox_nth(n);
        ui.edited = 1;
        say_knob(home_set(k) ? "KNOB" : "KNOB AS USUAL", ox_name[knob_id(k)]);
        return;
    }
    case V_GLOBAL1:
        if (k == 0u) { set.tempo = (uint16_t)step((int32_t)((bpm10() + 5u) / 10u), e, TEMPO_LO, TEMPO_HI); tempo_set(set.tempo); }
        else if (k == 1u) clock_int = set.clock_int = (uint8_t)step(set.clock_int, e, 0, 1);
        else if (k == 2u) { midi_ch = set.midi_ch = (uint8_t)step(set.midi_ch, e, 0, 16); }
        else { set.uni = (uint8_t)step(set.uni, e, 0, (int32_t)sizeof UNI_MAX - 1); uni_max = UNI_MAX[set.uni]; }
        break;
    case V_GLOBAL2:
        if (k == 0u) { set.theme = (uint8_t)step(set.theme, e, 0, NTHEMES - 1); theme_set(set.theme); ui.fresh = 1; }
        else if (k == 1u) bt_set(e > 0);
        else if (k == 2u) { set.vel_curve = (int8_t)step(set.vel_curve, e, -5, 5); touch_curve(set.vel_curve); }
        else { ui.banks = (uint8_t)step(ui.banks, e > 0 ? 1 : -1, 0, NBANKS - 1); ui.banks_t = 0; ui.msg_t = 0; }
        break;
    case V_GLOBAL3:                         /* (not a setting: never saved) */
        if (k) return;
        usb_set(e > 0);
        break;
    case V_CPU:
        if (k) return;
        test_set((uint32_t)step(ui.test, e > 0 ? 1 : -1, 0, 3));
        break;
    case V_BANK:
        if (k == 1u && set.br_src != SRC_ALL) { app_say("CATEGORIES: SOURCE ALL ONLY", 0); return; }
        if (k < 2u) {                       /* nothing loads until the cursor moves */
            if (k) set.br_cat = (uint8_t)step(set.br_cat, e, 0, OX_FACTORY_CATS);
            else set.br_src = (uint8_t)step(set.br_src, e, 0, NSRC - 1);
            set_touch();
            br_make();
            if (!k) src_name(v);
            say_knob(k ? "CATEGORY" : "SOURCE", k ? cat_name() : v);
        } else if (k == 2u) {
            uint32_t b = set.bank, s = set.slot;
            br_at(ui.br_pos, &b, &s);
            star_set(b, s, e > 0);          /* (an unstarred one stays listed until the list is made again) */
        } else br_swap(e < 0 ? 2u : 1u);
        return;
    case V_SAVE:
        if (k == 0u) ui.sv_bank = (uint32_t)step((int32_t)ui.sv_bank, e, OX_FACTORY_BANKS, OX_BANKS - 1);
        else if (k == 1u) ui.sv_slot = (uint32_t)step((int32_t)ui.sv_slot, e, 0, OX_SLOTS - 1);
        else if (k == 2u) ui.sv_pos = (uint32_t)step((int32_t)ui.sv_pos, e, 0, OX_NAME_LEN - 1);
        else ui.sv_name[ui.sv_pos] = CHARS[(uint32_t)((int32_t)char_at(ui.sv_name[ui.sv_pos]) + e % (int32_t)NCHARS + (int32_t)NCHARS) % NCHARS];
        if (k < 2u) { char t[OX_NAME_LEN + 1]; place(v, ui.sv_bank, ui.sv_slot); say_knob(v, ox_prog_name(&prog, ui.sv_bank, ui.sv_slot, t) ? "EMPTY" : t); }
        else { v[0] = ui.sv_name[ui.sv_pos]; v[1] = 0; say_knob("CHARACTER", v[0] == ' ' ? "SPACE" : v); }
        return;
    default: return;
    }
    if (ui.view != V_CPU && ui.view != V_GLOBAL3 && !(ui.view == V_GLOBAL2 && k == 3u)) set_touch();
    setting(k, v);
    say_knob(setting_name(k), v);
}

static void section(uint32_t s)             /* its last page; pressed again, the next, round */
{
    uint32_t v = ui.view;
    if (section_of(v) != s && ui.last[s]) { view_set(ui.last[s]); return; }
    do v = v + 1u < V_END ? v + 1u : V_PAGE; while (section_of(v) != s);
    view_set(v);
}
static void buttons(uint32_t btn)
{
    const uint32_t down = btn & ~in.btn, up = in.btn & ~btn, octs = 1u << B_OCTDN | 1u << B_OCTUP;
    uint32_t s, pinned = 0;
    in.btn = btn;
    sq_buttons(down, up);
    ar_button(down, up);
    if (down & ~(octs | 1u << B_PLAY | 1u << B_REC | 1u << B_ARP) && br_over()) { ui.br_over = 0; pinned = 1; }
    if (down & octs) {
        if ((btn & octs) == octs) { in.octave = 0; send(NOTES_END, 0, 0); app_say("ALL NOTES OFF", 0); }
        else {
            char t[8];
            in.octave = clamp(in.octave + (down >> B_OCTUP & 1u ? 1 : -1), -3, 3);
            num(put(t, in.octave < 0 ? "-" : in.octave ? "+" : ""), (uint32_t)(in.octave < 0 ? -in.octave : in.octave));
            app_say("OCTAVE", t);
        }
    }
    if (down >> B_HOME & 1u) view_set(ui.view == V_HOME || pinned ? V_BANK : V_HOME);     /* HOME; there, or over the list, the list */
    if (down >> B_SAVE & 1u) {
        if (ui.view == V_GLOBAL2 && ui.banks) banks_save();
        else if (ui.view != V_SAVE) { test_set(0); view_set(V_SAVE); }
        else if (save_write() == 0) view_set(V_HOME);
    }
    for (s = 0; s < OX_NSECTIONS; s++)
        if (s != OX_S_ARP && down >> SECTION_BTN[s] & 1u) section(s);
}

static int news_in(void);                   /* (ox_news.c) */
static void input(void)
{
    const uint32_t used = ~(1u << B_ARP | 1u << B_PLAY | 1u << B_REC);     /* (those three show what runs) */
    const uint32_t s = section_of(ui.view), pc = midi_pc;
    int32_t e;
    uint32_t k, lit;
    int news;
    touch_poll();
    notes(touch_keys());
    news = news_in();                       /* what's new has them all until it is read */
    if (!news) buttons(plat_buttons());
    if (pc) {                               /* MIDI: bank select (CC 0) and program change */
        midi_pc = 0;
        if (ox_prog_rec(&prog, pc >> 8 & 0xFFu, pc & 0x7Fu)) { load(pc >> 8 & 0xFFu, pc & 0x7Fu); br_follow(); }
    }
    if (!news) {
        if ((e = plat_enc(EN_PRESET)) != 0 && ui.view != V_SAVE) program(e);
        if ((e = plat_enc(EN_ALGO)) != 0)       /* (a knob is the view's own: the list over it goes) */
            view_set(ui.view == V_BANK || ui.view == V_SAVE ? V_HOME : walk(ui.view, e));
        for (k = 0; k < 4u; k++)
            if ((e = plat_enc(EN_K1 + (int)k)) != 0) { ui.br_over = 0; knob(k, e, 0); }
        if ((e = plat_enc(EN_SELECT)) != 0) {   /* the knob touched last, by its smallest step */
            ui.br_over = 0;
            if (ui.view == V_BANK) browse(e, 0);
            else knob(ui.view == V_SAVE ? 3u : ui.view == V_CPU ? 0u : ui.col, e, 1);
        }
    }
    lit = s == OX_S_ARP ? 0u : s < OX_NSECTIONS ? 1u << SECTION_BTN[s] : 1u << (ui.view == V_SAVE ? B_SAVE : B_HOME);
    if (in.octave) lit |= 1u << (in.octave < 0 ? B_OCTDN : B_OCTUP);      /* the octave is moved: that way */
    in.lit = (in.btn & used) | lit | sq_lights() | (uint32_t)ars.v[MV_ARP_ON] << B_ARP;
    plat_lights(in.lit, in.keys, used & ((1u << NB) - 1u), 0, 2);
}
