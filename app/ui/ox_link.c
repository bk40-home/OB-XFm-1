/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The live link with the web panel (docs/panel/link.js), over USB-MIDI, the same to the simulator and to an FM-1. The frames are
 * the library's (ox_library.c): F0 7D 4F 58 cmd data sum F7.
 *   computer    21 on            1: linked, for LINK_HOLD ms from now (the page says it again every 10 s); 0: not
 *               22 id value      set one thing (value: 14 bits, the high 7 first)
 *               23 bank slot     go to a slot, as the browser does (an empty one is Init)
 *               24 by            the banks' next patch: 1 .. 63 on, 127 .. 64 one and more back
 *               25               the patch list on the screen
 *   FM-1        82 bank slot slots-1 flags tempo(14 bits) uni record    what plays; flags: 1 edited, 2 the slot is starred,
 *                                and from bit 2 the MIDI channel (0: all, else 1 .. 16), so that the page's keys are heard.
 *                                After each 21, and when another patch, place or channel is there
 *               83 id value      one thing has changed here
 *               95 cmd id 0 what a 22, 23 or 24 not done (LIB_*); done is not said. 21 0 is answered with LIB_DONE
 * id: a parameter's number; from LINK_HOME: HOME's four knobs, the tempo, UNI MAX (its place in the list), the star, edited (only said).
 * No echo: lk.v is what the page knows. Each pass sends what differs from it, and what the page sets goes into it as well; so a
 * value refused comes back as it really is, by itself. Not linked: one comparison a pass. Main loop only. */
enum { LINK_ON = 21, LINK_SET, LINK_GO, LINK_STEP, LINK_LIST, LINK_IS = 82, LINK_ONE };
enum { LINK_HOME = OX_NPARAM, LINK_TEMPO = LINK_HOME + 4, LINK_UNI, LINK_STAR, LINK_EDITED, LINK_N };
#define LINK_HOLD 30000u
#define LINK_FEW 8u                         /* more changes than this at once: the whole */
_Static_assert(LINK_N <= 128, "an id is 7 bits");
static struct {
    uint32_t t, who;                        /* when the page was heard last; the name, the place and the channel it knows */
    uint16_t v[LINK_N];
    uint8_t on, whole;                      /* whole: an 82 is owed */
} lk;

static void link_now(uint16_t *v)
{
    uint32_t i;
    for (i = 0; i < OX_NPARAM; i++) v[i] = patch.q[i];
    for (i = 0; i < 4u; i++) v[LINK_HOME + i] = patch.home[i];
    v[LINK_TEMPO] = set.tempo;
    v[LINK_UNI] = set.uni;
    v[LINK_STAR] = (uint16_t)starred(set.bank, set.slot);
    v[LINK_EDITED] = ui.edited;
}
static uint32_t link_set(uint32_t id, uint32_t v)       /* LIB_* */
{
    uint16_t was;
    if (id < LINK_HOME) {
        if (ox_place(id) < 0 || v > ox_param[id].steps) return LIB_REFUSED;
        test_set(0);
        if ((was = patch.q[id]) == v) return LIB_DONE;
        patch.q[id] = (uint16_t)v;
        turned(id, was);
    } else if (id < LINK_TEMPO) {
        if (v != OX_HOME_NONE && (v >= OX_NPARAM || ox_place(v) < 0)) return LIB_REFUSED;
        patch.home[id - LINK_HOME] = (uint8_t)v;
        ui.edited = 1;
    } else if (id == LINK_TEMPO) {
        if (v < TEMPO_LO || v > TEMPO_HI) return LIB_REFUSED;
        tempo_set(set.tempo = (uint16_t)v);
        set_touch();
    } else if (id == LINK_UNI) {
        if (v >= sizeof UNI_MAX) return LIB_REFUSED;
        set.uni = (uint8_t)v;
        uni_max = UNI_MAX[v];
        set_touch();
    } else if (id == LINK_STAR) {
        if (v > 1u || !ox_prog_rec(&prog, set.bank, set.slot)) return LIB_REFUSED;
        if (set.bank >= OX_FACTORY_BANKS && sounding()) return LIB_BUSY;    /* (it is kept in the bank: flash) */
        star_set(set.bank, set.slot, (int)v);
        if ((uint32_t)starred(set.bank, set.slot) != v) return LIB_FLASH;
    } else return LIB_REFUSED;
    return LIB_DONE;
}
static void link_load(uint32_t bank, uint32_t slot)
{
    load(bank, slot);
    br_follow();
    lk.whole = 1;                           /* (the same slot again: the edits are gone) */
}

static int link_sysex(const uint8_t *d, uint32_t n)     /* cmd, data, sum */
{
    const uint32_t cmd = d[0];
    if (!lib_sum(d, n)) { lib_ack(cmd, 0, 0, LIB_BAD); return 1; }
    if (cmd == LINK_ON && n == 3u && d[1] <= 1u) {
        lk.on = lk.whole = d[1];
        lk.t = plat_ms();
        if (!lk.on) lib_ack(cmd, 0, 0, LIB_DONE);
    } else if (cmd == LINK_SET && n == 5u) {
        const uint32_t id = d[1], v = (uint32_t)d[2] << 7 | d[3], rc = link_set(id, v);
        if (id < LINK_N) lk.v[id] = (uint16_t)v;
        if (rc) lib_ack(cmd, id, 0, rc);
    } else if (cmd == LINK_GO && n == 4u) {
        if (d[2] >= ox_prog_slots(d[1])) lib_ack(cmd, d[1], d[2], LIB_REFUSED);
        else link_load(d[1], d[2]);
    } else if (cmd == LINK_STEP && n == 3u) {
        uint32_t b = set.bank, s = set.slot;
        ox_prog_next(&prog, &b, &s, d[1] < 64u ? (int32_t)d[1] : (int32_t)d[1] - 128);
        link_load(b, s);
    } else if (cmd == LINK_LIST && n == 2u) view_set(V_BANK);
    else lib_ack(cmd, 0, 0, LIB_BAD);
    return 1;
}

static void link_service(uint32_t now)      /* each pass, never a wait: what finds no room goes with the next */
{
    static uint16_t v[LINK_N];
    static uint8_t rec[OX_REC_SIZE], d[7u + LIB_REC7];
    uint32_t i, who, n = 0;
    if (!lk.on) return;
    if (now - lk.t > LINK_HOLD) { lk.on = 0; return; }
    link_now(v);
    who = hsh(hstr(HASH0, patch.name), (uint32_t)set.midi_ch << 16 | (uint32_t)set.bank << 8 | set.slot);
    for (i = 0; i < LINK_N; i++) n += v[i] != lk.v[i];
    if (lk.whole || who != lk.who || n > LINK_FEW) {
        if (plat_sysex_room() < sizeof d + 10u) return;
        d[0] = set.bank;
        d[1] = set.slot;
        d[2] = (uint8_t)(ox_prog_slots(set.bank) - 1u);
        d[3] = (uint8_t)(v[LINK_EDITED] | v[LINK_STAR] << 1 | (uint32_t)set.midi_ch << 2);
        d[4] = (uint8_t)(set.tempo >> 7);
        d[5] = set.tempo & 0x7Fu;
        d[6] = set.uni;
        ox_patch_pack(rec, &patch);
        lib_send(LINK_IS, d, 7u + lib_pack7(d + 7, rec, OX_REC_SIZE));
        for (i = 0; i < LINK_N; i++) lk.v[i] = v[i];
        lk.who = who;
        lk.whole = 0;
        return;
    }
    for (i = 0; n && i < LINK_N; i++) {
        if (v[i] == lk.v[i]) continue;
        if (plat_sysex_room() < 12u) return;
        d[0] = (uint8_t)i;
        d[1] = (uint8_t)(v[i] >> 7);
        d[2] = v[i] & 0x7Fu;
        lib_send(LINK_ONE, d, 3u);
        lk.v[i] = v[i];
        n--;
    }
}
