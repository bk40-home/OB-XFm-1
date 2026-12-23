/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The library page's transfers (docs/library.html, library/adapter-obxfm1.js), over USB-MIDI. SysEx, F0 7D 4F 58 cmd data sum F7:
 * cmd, data and sum add up to 0 in 7 bits. A record is 160 bytes (docs/PATCHES.md) as 183: 7 of them after a byte with their top
 * bits. Banks as MIDI's bank select has them: 0 .. 4 the factory's, 5 .. 12 the user's; slots 0 .. 127.
 *   computer    16              who are you
 *               17 bank slot n  read n slots from there (0: to the bank's end)
 *               18 bank slot record    write      19 bank slot    empty it      20 record    play it, nothing saved
 *   FM-1        80 name 0 version 0 banks voices     to 16
 *               81 bank slot [record]  a slot, to 17 (no record: empty)
 *               95 cmd bank slot what  to 18, 19, 20, and to a 17 that fails: LIB_* below
 * What is written is laid aside in flash (ox_prog_put) and kept, a bank at once, when something is read, another bank is written
 * or nothing has come for a while: a power cut or a cable pulled before that leaves the bank as it was. The page reads back
 * all it wrote. BUSY while voices or the effects sound: writing the flash would stop them. Main loop only. */
enum { LIB_WHO = 16, LIB_READ, LIB_WRITE, LIB_EMPTY, LIB_PLAY, LIB_IS = 80, LIB_SLOT = 81, LIB_ACK = 95 };
enum { LIB_DONE, LIB_BAD, LIB_REFUSED, LIB_BUSY, LIB_FLASH };
#define LIB_REC7 183u                       /* OX_REC_SIZE bytes, packed */
#define LIB_REST 1500u                      /* ms without a message: what was written is kept */
_Static_assert(OX_REC_SIZE + (OX_REC_SIZE + 6) / 7 == LIB_REC7, "the packed record's length");
static struct {
    uint32_t bank, slot, left;              /* a read going out */
    uint32_t t;                             /* the last write; 0 none since the last end */
    uint32_t to;                            /* the bank it went to */
    uint8_t mine;                           /* the program's own slot was written */
} lib;

static void lib_send(uint32_t cmd, const uint8_t *d, uint32_t n)
{
    static uint8_t f[LIB_REC7 + 14u];      /* (the longest: ox_link.c's 82) */
    uint32_t i, sum = cmd;
    f[0] = 0xF0; f[1] = 0x7D; f[2] = 0x4F; f[3] = 0x58; f[4] = (uint8_t)cmd;
    for (i = 0; i < n; i++) { f[5u + i] = d[i]; sum += d[i]; }
    f[5u + n] = (uint8_t)((0u - sum) & 0x7Fu);
    f[6u + n] = 0xF7;
    plat_sysex_send(f, n + 7u);
}
static void lib_ack(uint32_t cmd, uint32_t bank, uint32_t slot, uint32_t what)
{
    const uint8_t d[4] = {(uint8_t)cmd, (uint8_t)bank, (uint8_t)slot, (uint8_t)what};
    lib_send(LIB_ACK, d, 4);
}
/* what was written, kept; the program's own slot among it, and no edit on it: its new patch plays */
static int lib_end(void)
{
    const int rc = ox_prog_end(&prog);
    char s[8];
    if (!lib.t) return rc;
    lib.t = 0;
    if (rc) { lib.mine = 0; failed(rc); return rc; }
    if (lib.mine && !ui.edited && ox_prog_rec(&prog, set.bank, set.slot)) { ox_prog_get(&prog, set.bank, set.slot, &patch); patch_send(); }
    lib.mine = 0;
    bank_short(s, lib.to);
    app_say("FROM THE LIBRARY:", s);
    return 0;
}
static uint32_t lib_pack7(uint8_t *d, const uint8_t *r, uint32_t used)     /* a record, `used` bytes of it and the rest 0; LIB_REC7 */
{
    uint32_t i, n = 0;
    for (i = 0; i < OX_REC_SIZE; i++) {
        const uint32_t b = i < used ? r[i] : 0u;
        if (i % 7u == 0u) d[n++] = 0;
        d[n - 1u - i % 7u] = (uint8_t)(d[n - 1u - i % 7u] | (b >> 7) << (i % 7u));
        d[n++] = (uint8_t)(b & 0x7Fu);
    }
    return n;
}
static int lib_sum(const uint8_t *d, uint32_t n)            /* 1: cmd, data and sum add up */
{
    uint32_t i, sum = 0;
    for (i = 0; i < n; i++) sum += d[i];
    return !(sum & 0x7Fu);
}
static int lib_record(const uint8_t *d, ox_patch_t *p)      /* 0; -1 not a patch */
{
    uint8_t rec[OX_REC_SIZE];
    uint32_t i;
    for (i = 0; i < OX_REC_SIZE; i++) rec[i] = (uint8_t)(d[i / 7u * 8u + 1u + i % 7u] | (d[i / 7u * 8u] >> (i % 7u) & 1u) << 7);
    return ox_patch_unpack(p, rec);
}

static int lib_sysex(const uint8_t *d, uint32_t n)  /* cmd, data, sum */
{
    static ox_patch_t p PLAT_POOL;
    const uint32_t cmd = d[0], bank = n > 2u ? d[1] : 0u, slot = n > 3u ? d[2] : 0u;
    int rc;
    if (!lib_sum(d, n)) { lib_ack(cmd, 0, 0, LIB_BAD); return 1; }
    if (cmd == LIB_WHO && n == 2u) {
        char s[48], *q = put(s, APP_NAME) + 1;      /* (put ends it with a 0) */
#ifdef FM1B_BUILD
        q = num(q, FM1B_BUILD);
#else
        q = put(q, "dev");
#endif
        *++q = (char)OX_BANKS;
        *++q = (char)OX_VOICES;
        lib_send(LIB_IS, (const uint8_t *)s, (uint32_t)(q + 1 - s));
    } else if (cmd == LIB_READ && n == 5u) {
        const uint32_t all = ox_prog_slots(bank);
        lib.left = 0;
        if (slot >= all) { lib_ack(cmd, bank, slot, LIB_REFUSED); return 1; }
        if (lib_end()) { lib_ack(cmd, bank, slot, LIB_FLASH); return 1; }
        lib.bank = bank;
        lib.slot = slot;
        lib.left = !d[3] || d[3] > all - slot ? all - slot : d[3];
    } else if ((cmd == LIB_WRITE && n == 4u + LIB_REC7) || (cmd == LIB_EMPTY && n == 4u)) {
        if (cmd == LIB_WRITE && lib_record(d + 3, &p)) { lib_ack(cmd, bank, slot, LIB_BAD); return 1; }
        if (bank < OX_FACTORY_BANKS || slot >= ox_prog_slots(bank)) { lib_ack(cmd, bank, slot, LIB_REFUSED); return 1; }
        test_set(0);
        if (sounding()) {
            if (lib.t) lib.t = plat_ms() | 1u;
            lib_ack(cmd, bank, slot, LIB_BUSY);
            return 1;
        }
        rc = lib.t && lib.to != bank ? lib_end() : 0;
        if (!rc) rc = ox_prog_put(&prog, bank, slot, cmd == LIB_WRITE ? &p : 0);
        lib.t = plat_ms() | 1u;
        lib.to = bank;
        if (!rc && bank == set.bank && slot == set.slot) lib.mine = 1;
        if (rc) { lib.t = 0; lib.mine = 0; failed(rc); }
        lib_ack(cmd, bank, slot, rc ? LIB_FLASH : LIB_DONE);
    } else if (cmd == LIB_PLAY && n == 2u + LIB_REC7) {
        if (lib_record(d + 1, &p)) { lib_ack(cmd, 0, 0, LIB_BAD); return 1; }
        test_set(0);
        patch = p;
        patch.flags = 0;
        edit();
        say_knob(patch.name, "");
        lib_ack(cmd, 0, 0, LIB_DONE);
    } else lib_ack(cmd, 0, 0, LIB_BAD);
    return 1;
}

static void lib_service(void)               /* each pass: a read's next slots, as many as go without a wait */
{
    static uint8_t d[2u + LIB_REC7];
    while (lib.left && plat_sysex_room() >= sizeof d + 10u) {
        const uint8_t *r = ox_prog_rec(&prog, lib.bank, lib.slot);
        d[0] = (uint8_t)lib.bank;
        d[1] = (uint8_t)lib.slot;
        lib_send(LIB_SLOT, d, 2u + (r ? lib_pack7(d + 2, r, lib.bank < OX_FACTORY_BANKS ? OX_REC_USED : OX_REC_SIZE) : 0u));     /* (a factory record is the shorter) */
        lib.slot++;
        lib.left--;
    }
    if (lib.t && since(lib.t) >= LIB_REST) lib_end();
}
