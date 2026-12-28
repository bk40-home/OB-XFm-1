/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
#include "ox_prog.h"

#define MAGIC 0x31425846u                   /* "FXB1" */
#define NOWHERE 0xFFu

void ox_prog_init(ox_prog_t *g, const ox_prog_io_t *io)
{
    uint32_t i, used = 0;
    int ok;
    g->io = io;
    g->open = 0;
    ok = io->map_load(&g->map) == 0 && g->map.magic == MAGIC;
    for (i = 0; ok && i < OX_USER_BANKS; i++) {
        const uint32_t p = g->map.place[i];
        if (p == NOWHERE) continue;
        if (p >= OX_PLACES || used >> p & 1u) ok = 0;
        else used |= 1u << p;
    }
    if (ok) return;
    g->map.magic = MAGIC;
    for (i = 0; i < OX_USER_BANKS; i++) g->map.place[i] = NOWHERE;
}

uint32_t ox_prog_slots(uint32_t bank)
{
    if (bank < OX_FACTORY_BANKS) return (uint32_t)(ox_factory_bank_first[bank + 1u] - ox_factory_bank_first[bank]);
    return bank < OX_BANKS ? OX_SLOTS : 0u;
}

/* a user slot's bytes, empty or not; 0: the bank is nowhere, and it is not one of U1's starters */
static const uint8_t *raw(const ox_prog_t *g, uint32_t bank, uint32_t slot)
{
    const uint32_t p = g->map.place[bank - OX_FACTORY_BANKS];
    if (p == NOWHERE) return bank == OX_FACTORY_BANKS && slot < OX_STARTER_N ? ox_starter_rec[slot] : 0;
    return g->io->at(p * OX_BANK_BYTES + slot * OX_REC_SIZE);
}

const uint8_t *ox_prog_rec(const ox_prog_t *g, uint32_t bank, uint32_t slot)
{
    const uint8_t *r;
    if (slot >= ox_prog_slots(bank)) return 0;
    if (bank < OX_FACTORY_BANKS) return ox_factory_rec[ox_factory_bank_first[bank] + slot];
    r = raw(g, bank, slot);
    return r && r[OX_OFF_VERSION] == OX_REC_VERSION ? r : 0;
}

int ox_prog_get(const ox_prog_t *g, uint32_t bank, uint32_t slot, ox_patch_t *p)
{
    const uint8_t *r = ox_prog_rec(g, bank, slot);
    if (r) return ox_patch_unpack(p, r);
    ox_patch_init(p);
    return -1;
}

int ox_prog_name(const ox_prog_t *g, uint32_t bank, uint32_t slot, char *name)
{
    const uint8_t *r = ox_prog_rec(g, bank, slot);
    uint32_t i;
    for (i = 0; r && i < OX_NAME_LEN && r[OX_OFF_NAME + i]; i++) {
        const uint8_t c = r[OX_OFF_NAME + i];
        name[i] = c >= 32u && c < 127u ? (char)c : '?';
    }
    name[i] = 0;
    return r ? 0 : -1;
}

static int same(const uint8_t *a, const uint8_t *b, uint32_t n)
{
    while (n && a && *a == *b) { a++; b++; n--; }
    return n == 0;
}

/* the record at `at`, which is erased, and read back */
static int lay(const ox_prog_io_t *io, uint32_t at, const uint8_t *rec, uint32_t n)
{
    if (io->write(at, rec, n)) return OX_PROG_WRITE;
    return same(io->at(at), rec, n) ? 0 : OX_PROG_VERIFY;
}
static int is_put(const ox_prog_t *g, uint32_t slot) { return (g->put[slot >> 3] & 1u << (slot & 7u)) != 0u; }

int ox_prog_is_open(const ox_prog_t *g) { return g->open; }

int ox_prog_put(ox_prog_t *g, uint32_t bank, uint32_t slot, const ox_patch_t *p)
{
    const ox_prog_io_t *io = g->io;
    uint8_t rec[OX_REC_SIZE];
    uint32_t i, used = 0;
    int rc;
    if (bank < OX_FACTORY_BANKS || bank >= OX_BANKS || slot >= OX_SLOTS) return OX_PROG_RANGE;
    if (g->open && (g->to_bank != bank - OX_FACTORY_BANKS || is_put(g, slot)) && (rc = ox_prog_end(g)) != 0) return rc;
    if (!g->open) {
        for (i = 0; i < OX_USER_BANKS; i++)
            if (g->map.place[i] != NOWHERE) used |= 1u << g->map.place[i];
        for (i = 0; used >> i & 1u; i++) {} /* (eight banks, nine places) */
        g->to = (uint8_t)i;
        g->to_bank = (uint8_t)(bank - OX_FACTORY_BANKS);
        for (i = 0; i < sizeof g->put; i++) g->put[i] = 0;
        for (i = 0; i < OX_BANK_BYTES; i += OX_SECTOR)
            if (io->erase(g->to * OX_BANK_BYTES + i)) return OX_PROG_ERASE;
        g->open = 1;
    }
    if (p) {
        ox_patch_pack(rec, p);
        rc = lay(io, g->to * OX_BANK_BYTES + slot * OX_REC_SIZE, rec, OX_REC_SIZE);
        if (rc) { g->open = 0; return rc; }
    }
    g->put[slot >> 3] = (uint8_t)(g->put[slot >> 3] | 1u << (slot & 7u));
    return 0;
}

int ox_prog_end(ox_prog_t *g)
{
    const ox_prog_io_t *io = g->io;
    uint8_t page[256];                      /* (RAM: the flash is not readable while it is written) */
    uint32_t i, k, was;
    if (!g->open) return 0;
    g->open = 0;
    was = g->map.place[g->to_bank];
    for (i = 0; i < OX_BANK_BYTES; i += sizeof page) {
        const uint32_t at = g->to * OX_BANK_BYTES + i;
        const uint8_t *now;
        uint32_t blank = 1u;
        for (k = 0; k < sizeof page; k++) { /* 0xFF over a slot that was put: a write leaves it as it is */
            const uint32_t slot = (i + k) / OX_REC_SIZE;
            const uint8_t *old = is_put(g, slot) ? 0 : raw(g, OX_FACTORY_BANKS + g->to_bank, slot);
            page[k] = old ? old[(i + k) % OX_REC_SIZE] : 0xFFu;
            if (page[k] != 0xFFu) blank = 0;
        }
        if (!blank && io->write(at, page, sizeof page)) return OX_PROG_WRITE;
        now = io->at(at);
        for (k = 0; k < sizeof page; k++)
            if (!is_put(g, (i + k) / OX_REC_SIZE) && now[k] != page[k]) return OX_PROG_VERIFY;
    }
    g->map.place[g->to_bank] = g->to;
    if (io->map_save(&g->map) == 0) return 0;
    g->map.place[g->to_bank] = (uint8_t)was;
    return OX_PROG_MAP;
}

/* only the map changes: their places are free again, and erased when they are next used */
int ox_prog_renew(ox_prog_t *g, uint32_t banks)
{
    const int rc = ox_prog_end(g);
    const ox_prog_map_t was = g->map;
    uint32_t i;
    if (rc) return rc;
    for (i = 0; i < OX_USER_BANKS; i++)
        if (banks >> i & 1u) g->map.place[i] = NOWHERE;
    if (g->io->map_save(&g->map) == 0) return 0;
    g->map = was;
    return OX_PROG_MAP;
}

int ox_prog_save(ox_prog_t *g, uint32_t bank, uint32_t slot, const ox_patch_t *p)
{
    const ox_prog_io_t *io = g->io;
    uint8_t rec[OX_REC_SIZE];
    const uint8_t *old;
    uint32_t i;
    int rc;
    if (bank < OX_FACTORY_BANKS || bank >= OX_BANKS || slot >= OX_SLOTS) return OX_PROG_RANGE;
    if ((rc = ox_prog_end(g)) != 0) return rc;
    old = raw(g, bank, slot);
    for (i = 0; old && i < OX_REC_SIZE && old[i] == 0xFFu; i++) {}
    if (old && i == OX_REC_SIZE) {          /* never used: where it is, its first byte last */
        const uint32_t at = g->map.place[bank - OX_FACTORY_BANKS] * OX_BANK_BYTES + slot * OX_REC_SIZE;
        ox_patch_pack(rec, p);
        rc = lay(io, at + 1u, rec + 1, OX_REC_SIZE - 1u);
        return rc ? rc : lay(io, at, rec, 1u);
    }
    rc = ox_prog_put(g, bank, slot, p);
    return rc ? rc : ox_prog_end(g);
}

void ox_prog_next(const ox_prog_t *g, uint32_t *bank, uint32_t *slot, int32_t by)
{
    uint32_t b = *bank, s = *slot;
    while (by) {
        do {                                /* (it ends: the factory's slots are never empty) */
            if (by > 0) {
                if (++s >= ox_prog_slots(b)) { s = 0; b = b + 1u < OX_BANKS ? b + 1u : 0u; }
            } else if (s) s--;
            else { b = b ? b - 1u : OX_BANKS - 1u; s = ox_prog_slots(b) - 1u; }
        } while (!ox_prog_rec(g, b, s));
        by += by > 0 ? -1 : 1;
    }
    *bank = b;
    *slot = s;
}

int ox_prog_own(const ox_prog_t *g, uint32_t b) { return g->map.place[b] != NOWHERE; }

int ox_prog_free(const ox_prog_t *g, uint32_t *bank, uint32_t *slot)
{
    uint32_t b, s;
    for (b = OX_FACTORY_BANKS; b < OX_BANKS; b++)
        for (s = 0; s < OX_SLOTS; s++)
            if (!ox_prog_rec(g, b, s)) { *bank = b; *slot = s; return 0; }
    return -1;
}
