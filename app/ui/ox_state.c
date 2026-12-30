/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* What the player has: the settings, the program and its patch, the banks in flash, the view. Part of the unity build; the main
 * loop's own (what the render needs of it goes through app.c's send, patch_send, tempo_set, uni_max, midi_ch). */

/* ms since t. A time is kept as plat_ms() | 1 (0 says none), so it can lie one ahead: that is 0, not 2^32 - 1 */
static uint32_t since(uint32_t t) { const uint32_t d = plat_ms() - t; return d > 0x80000000u ? 0u : d; }

/* ---- the flash (docs/PATCHES.md): the banks' nine places, then the store's objects (app.h) */
#define BANKS_AT PLAT_DATA_LO
_Static_assert(BANKS_AT + OX_PROG_BYTES <= 0xD8000u, "the banks run into the store");
static const uint8_t *io_at(uint32_t off) { return plat_data(BANKS_AT + off); }
static int io_erase(uint32_t off) { return plat_data_erase(BANKS_AT + off); }
static int io_write(uint32_t off, const uint8_t *s, uint32_t n) { return plat_data_write(BANKS_AT + off, s, n); }
static int io_map_load(ox_prog_map_t *m) { return plat_store_load(OBJ_BANKS, m, sizeof *m) == (int)sizeof *m ? 0 : -1; }
static int io_map_save(const ox_prog_map_t *m) { return plat_store_save(OBJ_BANKS, m, sizeof *m); }
static const ox_prog_io_t PROG_IO = {io_at, io_erase, io_write, io_map_load, io_map_save};
static ox_prog_t prog;

/* ---- the settings: saved by themselves, once nothing sounds */
#define SET_MAGIC 0x3153584Fu               /* "OXS1": another layout, another number */
#define TEMPO_LO 30u
#define TEMPO_HI 300u
/* where the list takes its patches from: every bank (or one of OB-Xf's categories: the factory's alone), the favourites, a user bank */
enum { SRC_ALL, SRC_FAVS, SRC_USER, NSRC = SRC_USER + OX_USER_BANKS };
static const uint8_t UNI_MAX[] = {0, 2, 3, 4, 6};   /* 0: OFF */
typedef struct {
    uint32_t magic;
    uint16_t tempo;
    uint8_t clock_int;                      /* 1: a MIDI clock does not count */
    uint8_t midi_ch;                        /* 0: all, else 1 .. 16 */
    uint8_t uni;                            /* a place in UNI_MAX */
    uint8_t bt_off, theme;
    int8_t vel_curve;                       /* touch_curve's -5 .. 5 */
    uint8_t bank, slot;                     /* the program at power-on */
    uint8_t br_src, br_cat;                 /* the list's SOURCE and CATEGORY (0 in a record from before they were there) */
    uint8_t fav[(OX_FACTORY_N + 7) / 8];    /* the factory's favourites (a user patch keeps its own star) */
    uint8_t news;                           /* how many of ox_news.c's it has been told (0 in a record from before it was there: that byte was spare) */
} set_t;
_Static_assert(__builtin_offsetof(set_t, news) == 94u && sizeof(set_t) == 96u, "the settings' record: another size, and every FM-1 loses its own");
static set_t set;
static uint32_t set_t0;                     /* when a setting changed last; 0: all saved */

int app_bt_on(void) { return !set.bt_off; }
static void set_touch(void) { set_t0 = plat_ms() | 1u; }
static void news_load(void);                /* (ox_news.c) */
static void set_load(void)
{
    static const set_t DEF = {.magic = SET_MAGIC, .tempo = 120};
    if (plat_store_load(OBJ_SET, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.tempo < TEMPO_LO ||
        set.tempo > TEMPO_HI || set.clock_int > 1u || set.midi_ch > 16u || set.uni >= sizeof UNI_MAX || set.bt_off > 1u ||
        set.theme >= NTHEMES || set.vel_curve < -5 || set.vel_curve > 5 || set.slot >= ox_prog_slots(set.bank))
        { uint32_t b, own = 0; set = DEF; for (b = 0; b < OX_USER_BANKS; b++) own |= ox_prog_own(&prog, b) ? 1u : 0u; set.news = own ? 0u : 0xFFu; }     /* (banks but no settings: not new) */
    news_load();
    if (set.br_src >= NSRC || set.br_cat > OX_FACTORY_CATS) set.br_src = set.br_cat = 0;
}
static void bt_set(int on)
{
    if (on == !set.bt_off) return;
    set.bt_off = (uint8_t)!on;
    plat_ble_enable(on);
    set_touch();
}
static void set_service(uint32_t now)
{
    if (!set_t0 || since(set_t0) < 4000u || sounding()) return;
    set_t0 = plat_store_save(OBJ_SET, &set, sizeof set) == 0 ? 0u : now | 1u;      /* (else again in 4 s) */
}

/* ---- the views, in ALGORITHM's order: HOME, the patch's pages, GLO's own; then the two that are not in the walk; and the effects',
 * the sequencer's and the arpeggiator's, which ALGORITHM has by the buttons' places: walk() */
#define NFX 6u
enum { V_HOME, V_PAGE, V_KNOBS = V_PAGE + OX_NPAGES, V_GLOBAL1, V_GLOBAL2, V_GLOBAL3, V_CPU, V_BANK, V_SAVE, V_FX, V_SEQ = V_FX + NFX, V_CLICK, V_ARP, V_END = V_ARP + 2 };
static struct {
    uint32_t view;
    uint32_t last[OX_NSECTIONS];            /* the view a section showed last */
    uint32_t col, col_t;                    /* the knob in hand, and when it moved */
    uint8_t fresh;                          /* draw everything */
    uint8_t edited;                         /* the patch is not the program's any more */
    uint8_t test;                           /* the CPU test: 0, 1 the voice, 2 and the LFOs, 3 and the effects */
    int32_t br_pos;                         /* the list's cursor; -1: what plays is not in it, a step on is its first */
    uint32_t br_over;                       /* PRESET was turned then, on another view: the list lies over it; 0 not */
    uint32_t br_t;                          /* the last step in the list */
    uint8_t br_side;                        /* KNOB 4, br_other: 0 nothing there, 1 the sound from before, 2 the one after */
    uint8_t banks;                          /* GLOBAL 2's BANKS: BANKS_* */
    uint32_t banks_t;                       /* SAVE was pressed there once, then; 0 not */
    uint32_t sv_bank, sv_slot, sv_pos;
    char sv_name[OX_NAME_LEN + 1];
    char msg[40];                           /* at the foot for a while */
    uint32_t msg_t;
} ui;

static uint32_t section_of(uint32_t view)
{
    return view >= V_PAGE && view < V_KNOBS ? ox_page[view - V_PAGE].section : view >= V_KNOBS && view <= V_CPU ? OX_S_GLO : view >= V_ARP ? OX_S_ARP : view >= V_SEQ ? OX_S_SEQ : view >= V_FX ? OX_S_FX : OX_NSECTIONS;
}
static uint32_t walk(uint32_t view, int32_t by)     /* ALGORITHM's steps from a view, round: HOME and the patch's to SEL, FX, GLO, ARP, SEQ */
{
    uint32_t glo = V_PAGE, i, n = 0, at = 0;
    while (section_of(glo) != OX_S_GLO) glo++;
    const uint32_t run[5][2] = {{V_HOME, glo}, {V_FX, V_SEQ}, {glo, V_CPU + 1}, {V_ARP, V_END}, {V_SEQ, V_ARP}};     /* from, up to */
    for (i = 0; i < 5u; i++) {
        if (view >= run[i][0] && view < run[i][1]) at = n + view - run[i][0];
        n += run[i][1] - run[i][0];
    }
    at = (uint32_t)((((int32_t)at + by) % (int32_t)n + (int32_t)n) % (int32_t)n);
    for (i = 0; at >= run[i][1] - run[i][0]; i++) at -= run[i][1] - run[i][0];
    return run[i][0] + at;
}
static uint32_t knob_id(uint32_t k)         /* the parameter under knob k, OX_NONE none */
{
    static const uint8_t DEF[4] = {OX_P_FILTER_CUTOFF, OX_P_FILTER_RESONANCE, OX_P_FILTER_ENV_AMOUNT, OX_P_AMP_ENV_RELEASE};
    if (ui.view >= V_PAGE && ui.view < V_KNOBS) return ox_page[ui.view - V_PAGE].id[k];
    if (ui.view != V_HOME && ui.view != V_KNOBS) return OX_NONE;
    return ox_place(patch.home[k]) >= 0 ? patch.home[k] : DEF[k];
}
static int hot(uint32_t k) { return k == ui.col && ui.col_t && since(ui.col_t) < 1500u; }
static int hot_in(uint32_t a, uint32_t b)
{
    const uint32_t id = ui.col < 4u && hot(ui.col) ? knob_id(ui.col) : OX_NONE;
    return id != OX_NONE && id >= a && id <= b;
}

/* ---- words: at the foot, and to the screen reader */
static void message(const char *a, const char *b)
{
    char *p = ui.msg;
    while (*a && p < ui.msg + sizeof ui.msg - 2) *p++ = *a++;
    if (b && *b) { *p++ = ' '; while (*b && p < ui.msg + sizeof ui.msg - 1) *p++ = *b++; }
    *p = 0;
    ui.msg_t = plat_ms() | 1u;
}
void app_say(const char *a, const char *b)  /* (the platform's too) */
{
    message(a, b);
    ann_say(ui.msg, 0, ANN_NOW);
}
static void say_knob(const char *name, const char *val)     /* a knob turning: said when it rests */
{
    char t[64], *p = t;
    if (!ann_on()) return;
    p = put(p, name); *p++ = ' '; put(p, val);
    ann_later(t, ANN_NOW, 250u, plat_ms());
}

static char *bank_short(char *b, uint32_t bank)             /* "F1", "U3" */
{
    *b++ = bank < OX_FACTORY_BANKS ? 'F' : 'U';
    return num(b, bank < OX_FACTORY_BANKS ? bank + 1u : bank - OX_FACTORY_BANKS + 1u);
}
static char *bank_long(char *b, uint32_t bank)              /* "F1 BASS LEAD", "USER 3" */
{
    const char *s;
    if (bank >= OX_FACTORY_BANKS) return num(put(b, "USER "), bank - OX_FACTORY_BANKS + 1u);
    b = put(bank_short(b, bank), " ");
    for (s = ox_factory_bank_name[bank]; *s; s++) *b++ = *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s;
    *b = 0;
    return b;
}
static char *num3(char *b, uint32_t v) { *b++ = (char)('0' + v / 100u % 10u); *b++ = (char)('0' + v / 10u % 10u); *b++ = (char)('0' + v % 10u); *b = 0; return b; }
static char *place(char *b, uint32_t bank, uint32_t slot) { b = bank_short(b, bank); *b++ = ' '; return num3(b, slot + 1u); }

/* ---- the program */
static void test_set(uint32_t t);
static void mo_rest(void);                  /* (ox_sequencer.c: the patch as it is without the sequencer's knobs) */
static void load(uint32_t bank, uint32_t slot)
{
    char t[8];
    test_set(0);
    mo_rest();
    ox_prog_get(&prog, bank, slot, &patch);
    set.bank = (uint8_t)bank;
    set.slot = (uint8_t)slot;
    set_touch();
    ui.edited = 0;
    patch_send();
    place(t, bank, slot);
    say_knob(patch.name, t);
}
static void edit(void) { ui.edited = 1; patch_send(); }

static int starred(uint32_t bank, uint32_t slot)
{
    const uint8_t *r = ox_prog_rec(&prog, bank, slot);
    if (bank >= OX_FACTORY_BANKS) return r && (r[OX_OFF_FLAGS] & OX_FLAG_FAVOURITE);
    slot += ox_factory_bank_first[bank];
    return set.fav[slot >> 3] >> (slot & 7u) & 1u;
}
static void failed(int rc) { char t[8]; num(put(t, "-"), (uint32_t)-rc); app_say("NOT SAVED: FLASH ERROR", t); }
static void star_set(uint32_t bank, uint32_t slot, int on)
{
    if (!ox_prog_rec(&prog, bank, slot) || starred(bank, slot) == on) return;
    if (bank >= OX_FACTORY_BANKS) {         /* (the slot's own patch, not the one being edited) */
        static ox_patch_t p PLAT_POOL;
        int rc;
        ox_prog_get(&prog, bank, slot, &p);
        p.flags = (uint8_t)((p.flags & ~OX_FLAG_FAVOURITE) | (on ? OX_FLAG_FAVOURITE : 0u));
        rc = ox_prog_save(&prog, bank, slot, &p);
        if (rc) { failed(rc); return; }
        if (bank == set.bank && slot == set.slot) patch.flags = p.flags;
    } else {
        const uint32_t k = ox_factory_bank_first[bank] + slot;
        set.fav[k >> 3] = (uint8_t)((set.fav[k >> 3] & ~(1u << (k & 7u))) | (uint32_t)on << (k & 7u));
        set_touch();
    }
    app_say(on ? "STARRED" : "STAR REMOVED", 0);
}

/* ---- the list: what PRESET steps through, on every view. SOURCE and CATEGORY only choose from the banks: a patch's bank and slot
 * (MIDI's, the favourites', the pages') are the same in all of them */
#define BR_MOST (OX_FACTORY_N + OX_USER_BANKS * OX_SLOTS)
static uint16_t br_list[BR_MOST] PLAT_POOL;     /* bank << 8 | slot */
static uint32_t br_n;
static int br_at(int32_t i, uint32_t *bank, uint32_t *slot)     /* row i; 0: there is none */
{
    if (i < 0 || i >= (int32_t)br_n) return 0;
    *bank = (uint32_t)br_list[i] >> 8;
    *slot = br_list[i] & 127u;
    return 1;
}
static void br_find(void)                   /* the cursor to what plays */
{
    const uint32_t at = (uint32_t)set.bank << 8 | set.slot;
    for (ui.br_pos = (int32_t)br_n - 1; ui.br_pos >= 0 && br_list[ui.br_pos] != at; ui.br_pos--) {}
}
static void br_make(void)
{
    uint32_t b, s;
    for (b = 0, br_n = 0; b < OX_BANKS; b++)
        for (s = 0; s < ox_prog_slots(b); s++) {
            const int in = set.br_src == SRC_FAVS ? starred(b, s)
                         : set.br_src >= SRC_USER ? b == OX_FACTORY_BANKS + set.br_src - (uint32_t)SRC_USER
                         : set.br_cat ? b < OX_FACTORY_BANKS && ox_factory_cat[ox_factory_bank_first[b] + s] == set.br_cat - 1u
                         : ox_prog_rec(&prog, b, s) != 0;
            if (in) br_list[br_n++] = (uint16_t)(b << 8 | s);
        }
    br_find();
}
static void br_follow(void)                 /* another place, not by the list (MIDI, a page, SAVE, power-on): it goes along */
{
    ui.br_side = 0;
    br_make();
    if (ui.br_pos >= 0) return;
    set.br_src = SRC_ALL;
    set.br_cat = 0;
    br_make();
}
/* KNOB 4 left: the sound from before the list was used, edits and all; right: the one after again. Steps less than 30 s apart are
 * one use of it, unless the sound was edited in between: an edited one is always kept */
typedef struct { ox_patch_t p; uint8_t bank, slot, edited; } br_sound_t;
static br_sound_t br_other PLAT_POOL;
static void br_hear(br_sound_t *to)
{
    mo_rest();
    to->p = patch; to->bank = set.bank; to->slot = set.slot; to->edited = ui.edited;
}
static void br_keep(void)                   /* before a step loads */
{
    if (ui.br_side != 1u || ui.edited || since(ui.br_t) > 30000u) br_hear(&br_other);
    ui.br_side = 1;
    ui.br_t = plat_ms();
}
static void br_swap(uint32_t side)
{
    static br_sound_t was PLAT_POOL;
    const int32_t pos = ui.br_pos;
    if (!ui.br_side || ui.br_side == side) return;
    test_set(0);
    br_hear(&was);
    patch = br_other.p; set.bank = br_other.bank; set.slot = br_other.slot; ui.edited = br_other.edited;
    br_other = was;
    ui.br_side = (uint8_t)side;
    set_touch();
    patch_send();
    br_find();
    if (ui.br_pos < 0) ui.br_pos = pos;
    app_say(side == 2u ? "BEFORE:" : "NOW:", patch.name);
}
static int br_over(void) { return ui.br_over && since(ui.br_over) < 2000u; }
static char *src_name(char *b)
{
    return set.br_src == SRC_ALL ? put(b, "ALL") : set.br_src == SRC_FAVS ? put(b, "FAVS") : num(put(b, "U"), set.br_src - (uint32_t)SRC_USER + 1u);
}
static const char *cat_name(void) { return set.br_cat ? ox_factory_cat_name[set.br_cat - 1u] : "ALL"; }

/* ---- SAVE */
static const char CHARS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-+.,&'()#!/:";
#define NCHARS (sizeof CHARS - 1u)
static void save_open(void)
{
    uint32_t i, end = 0;
    if (set.bank >= OX_FACTORY_BANKS) { ui.sv_bank = set.bank; ui.sv_slot = set.slot; }
    else if (ox_prog_free(&prog, &ui.sv_bank, &ui.sv_slot)) { ui.sv_bank = OX_FACTORY_BANKS; ui.sv_slot = 0; }
    ui.sv_pos = 0;
    for (i = 0; i < OX_NAME_LEN; i++) {     /* spaces to its end, for the cursor */
        if (!patch.name[i]) end = 1;
        ui.sv_name[i] = end ? ' ' : patch.name[i];
    }
    ui.sv_name[OX_NAME_LEN] = 0;
}
static int save_write(void)
{
    char was[OX_NAME_LEN + 1], t[8];
    const uint8_t flags = patch.flags;
    uint32_t i, n = OX_NAME_LEN;
    int rc;
    mo_rest();
    while (n && ui.sv_name[n - 1u] == ' ') n--;
    for (i = 0; i <= OX_NAME_LEN; i++) { was[i] = patch.name[i]; patch.name[i] = i < n ? ui.sv_name[i] : 0; }
    if (!n) put(patch.name, "Untitled");
    if (ui.sv_bank != set.bank || ui.sv_slot != set.slot) patch.flags = 0;      /* (a copy is not a favourite yet) */
    rc = ox_prog_save(&prog, ui.sv_bank, ui.sv_slot, &patch);
    if (rc) {
        for (i = 0; i <= OX_NAME_LEN; i++) patch.name[i] = was[i];
        patch.flags = flags;
        failed(rc);
        return rc;
    }
    set.bank = (uint8_t)ui.sv_bank;
    set.slot = (uint8_t)ui.sv_slot;
    set_touch();
    ui.edited = 0;
    br_follow();
    place(t, set.bank, set.slot);
    app_say("SAVED TO", t);
    return 0;
}

/* ---- GLOBAL 2's BANKS: the user banks as a new FM-1 has them, U1 alone or all eight. Chosen by the knob, done by SAVE pressed twice */
enum { BANKS_KEEP, BANKS_U1, BANKS_ALL, NBANKS };
static void banks_save(void)
{
    int rc;
    if (!ui.banks_t || since(ui.banks_t) > 5000u) {
        ui.banks_t = plat_ms() | 1u;
        app_say(ui.banks == BANKS_ALL ? "SAVE AGAIN: ERASES U1 TO U8" : "SAVE AGAIN: ERASES YOUR U1", 0);
        return;
    }
    ui.banks_t = 0;
    test_set(0);
    rc = ox_prog_renew(&prog, ui.banks == BANKS_ALL ? 0xFFu : 1u);
    if (rc) { failed(rc); return; }
    if (set.bank == OX_FACTORY_BANKS || (ui.banks == BANKS_ALL && set.bank > OX_FACTORY_BANKS)) load(OX_FACTORY_BANKS, 0);     /* (its place holds another now) */
    br_follow();
    app_say(ui.banks == BANKS_ALL ? "U1 NEW, U2 TO U8 EMPTY" : "U1 NEW, THE OTHERS KEPT", 0);
    ui.banks = BANKS_KEEP;
}

/* ---- the CPU test: the dearest voice as a patch (every wave, sync, cross-mod, ring, noise, the 4-pole, 12 voices), lfos: and
 * both LFOs, every wave of theirs that sounds together, on pitch, cutoff, width and level; a chord of 12 notes, held. The
 * player's own patch stays in `patch` */
static void test_patch(ox_patch_t *p, int lfos)
{
    static const struct { uint8_t i; uint16_t q; } SET_[] = {
        {OX_P_POLYPHONY, 11}, {OX_P_OSC1_PULSE_WAVE, 1}, {OX_P_OSC2_PULSE_WAVE, 1}, {OX_P_OSC2_PITCH, 3107}, {OX_P_OSC_PW, 1600},
        {OX_P_OSC_CROSSMOD, 500}, {OX_P_OSC_SYNC, 1}, {OX_P_OSC1_MIX, 3200}, {OX_P_OSC2_MIX, 3200}, {OX_P_RING_MOD_MIX, 1600},
        {OX_P_NOISE_MIX, 400}, {OX_P_FILTER_CUTOFF, 2000}, {OX_P_FILTER_RESONANCE, 2000}, {OX_P_FILTER_MODE, 1200},
        {OX_P_FILTER4_POLE_MODE, 1}, {OX_P_FILTER_ENV_AMOUNT, 1200}, {OX_P_FILTER_ENV_ATTACK, 2400}, {OX_P_FILTER_ENV_DECAY, 2800},
        {OX_P_FILTER_ENV_SUSTAIN, 2000}, {OX_P_ENV_TO_PITCH_AMOUNT, 300}, {OX_P_ENV_TO_PW_AMOUNT, 1000}, {OX_P_VOLUME, 400}};
    uint32_t i;
    ox_patch_init(p);
    for (i = 0; i < sizeof SET_ / sizeof SET_[0]; i++) p->q[SET_[i].i] = SET_[i].q;
    if (!lfos) return;
    for (i = 0; i < 2u; i++) {              /* the LFOs' parameters are in the same order */
        uint16_t *q = p->q + (i ? OX_P_LFO2_TEMPO_SYNC - OX_P_LFO1_TEMPO_SYNC : 0);
        uint32_t k;
        q[OX_P_LFO1_RATE] = (uint16_t)(i ? 2200 : 2000);
        q[OX_P_LFO1_MOD_AMOUNT1] = 600;
        q[OX_P_LFO1_MOD_AMOUNT2] = 1000;
        q[OX_P_LFO1_WAVE1] = 800;           /* sine, saw and glide */
        q[OX_P_LFO1_WAVE2] = q[OX_P_LFO1_WAVE3] = 2800;
        q[OX_P_LFO1_PW] = 1000;
        for (k = OX_P_LFO1_TO_OSC1_PITCH; k <= OX_P_LFO1_TO_VOLUME; k++) q[k] = 1;
    }
}
static void fx_now(void);                   /* (ox_effects.c) */
static void arp_off(void);                  /* (ox_arpeggio.c) */
static void test_set(uint32_t t)
{
    static ox_patch_t p PLAT_POOL;
    uint32_t i;
    if (t == ui.test) return;
    if (t) { ox_seq_play(&seq, 0); arp_off(); mo_rest(); }
    send(NOTES_END, 0, 0);
    ui.test = (uint8_t)t;
    peak_reset();
    fx_now();
    if (!t) { patch_send(); return; }
    test_patch(&p, t >= 2u);
    patch_send_as(&p);
    for (i = 0; i < 12u; i++)               /* 60, 65 .. 85, then 67 .. 92 between them */
        send(NOTE_START, 60u + 5u * i - (i >= 6u ? 23u : 0u), 100u);
}

static void view_say(void);
static void view_set(uint32_t v)
{
    if (ui.view == V_CPU && v != V_CPU) test_set(0);
    if (v == V_SAVE) save_open();
    if (v == V_BANK) br_make();
    ui.br_over = 0;
    ui.banks = 0;                           /* (KEEP: it is not a setting) */
    ui.banks_t = 0;
    if (v == V_CPU) peak_reset();
    ui.view = v;
    ui.col_t = 0;
    ui.fresh = 1;
    if (section_of(v) < OX_NSECTIONS) ui.last[section_of(v)] = v;
    view_say();
}
