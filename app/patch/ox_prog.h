/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The banks: the factory's (read-only, ox_factory.h) and eight user banks of 128 in flash. No FM-1 code: the flash is
 * reached through ox_prog_io_t, so another board (the Teensy) brings its own.
 *
 *   ox_prog_init(&g, &io)                 the map read; without one (a new FM-1, another firmware's data) every bank is as new
 *   ox_prog_slots(bank)                   how many slots bank 0 .. OX_BANKS - 1 has
 *   ox_prog_rec(&g, bank, slot)           the record in place, 0: empty
 *   ox_prog_get(&g, bank, slot, &p)       0; -1 empty (p = Init)
 *   ox_prog_name(&g, bank, slot, name)    the name alone (OX_NAME_LEN + 1 bytes); 0, -1 empty
 *   ox_prog_save(&g, bank, slot, &p)      a user bank's slot; 0, or OX_PROG_*
 *   ox_prog_put(&g, bank, slot, &p)       many at once (the library page): the slot laid aside, p 0: emptied; 0, or OX_PROG_*
 *   ox_prog_end(&g)                       those kept: until then the bank reads as it was; 0 (none open, too), or OX_PROG_*
 *   ox_prog_renew(&g, banks)             user banks (bit 0: U1) as new: U1 the starters, the others empty; 0, or OX_PROG_*, all as it was
 *   ox_prog_is_open(&g)                   1: slots laid aside and not kept yet
 *   ox_prog_next(&g, &bank, &slot, by)    `by` patches on (or back), empty slots skipped, bank after bank, round
 *   ox_prog_own(&g, b)                    1: user bank b (0: U1) has been saved into, 0: it is as new
 *   ox_prog_free(&g, &bank, &slot)        the first empty user slot; 0, -1 all full
 *
 * U1 is not empty before its first save: it reads as the starter patches (ox_starter.h). Nothing is written for that; the first
 * save into U1 takes them along into its place, and from then on they are the user's to change or empty.
 *
 * A bank is five 4 KiB sectors; there is room for nine, so one place is always free. A save into a slot that holds something
 * writes the whole bank, changed, into the free place, reads it back, then saves the map (which place holds which bank):
 * a power cut before that leaves the old bank. A save into a slot never used is written where it is, its first byte last:
 * a cut before that leaves it empty.
 * ox_prog_put writes into that free place too, a bank of slots for one erase of it; ox_prog_end adds the slots not put and saves
 * the map. A put into another bank, one into the same slot again, or a save ends the one before by itself. One that fails
 * leaves the bank as it was before the first put. */
#pragma once
#include <stdint.h>
#include "ox_factory.h"
#include "ox_patch.h"
#include "ox_starter.h"

#define OX_USER_BANKS 8u
#define OX_SLOTS 128u
#define OX_BANKS (OX_FACTORY_BANKS + OX_USER_BANKS)
#define OX_SECTOR 4096u
#define OX_BANK_BYTES (OX_SLOTS * OX_REC_SIZE)
#define OX_PLACES (OX_USER_BANKS + 1u)
#define OX_PROG_BYTES (OX_PLACES * OX_BANK_BYTES)   /* the flash it needs: 184,320 */

enum { OX_PROG_RANGE = -1, OX_PROG_ERASE = -2, OX_PROG_WRITE = -3, OX_PROG_VERIFY = -4, OX_PROG_MAP = -5 };

typedef struct {
    uint32_t magic;
    uint8_t place[OX_USER_BANKS];           /* where each bank is; 0xFF: nowhere, as new (U1 the starters, else empty) */
} ox_prog_map_t;

typedef struct {                            /* offsets from the start of the area; 0 = done */
    const uint8_t *(*at)(uint32_t off);     /* read in place */
    int (*erase)(uint32_t off);             /* the sector at off, to 0xFF */
    int (*write)(uint32_t off, const uint8_t *src, uint32_t n);     /* bits 1 to 0 only */
    int (*map_load)(ox_prog_map_t *m);
    int (*map_save)(const ox_prog_map_t *m);    /* whole or not at all */
} ox_prog_io_t;

typedef struct {
    const ox_prog_io_t *io;
    ox_prog_map_t map;
    uint8_t open;                           /* slots laid aside: */
    uint8_t to_bank, to;                    /* of which user bank (0 ..), in which place */
    uint8_t put[OX_SLOTS / 8u];             /* which slots, a bit each */
} ox_prog_t;

void ox_prog_init(ox_prog_t *g, const ox_prog_io_t *io);
uint32_t ox_prog_slots(uint32_t bank);
const uint8_t *ox_prog_rec(const ox_prog_t *g, uint32_t bank, uint32_t slot);
int ox_prog_get(const ox_prog_t *g, uint32_t bank, uint32_t slot, ox_patch_t *p);
int ox_prog_name(const ox_prog_t *g, uint32_t bank, uint32_t slot, char *name);
int ox_prog_save(ox_prog_t *g, uint32_t bank, uint32_t slot, const ox_patch_t *p);
int ox_prog_put(ox_prog_t *g, uint32_t bank, uint32_t slot, const ox_patch_t *p);
int ox_prog_end(ox_prog_t *g);
int ox_prog_renew(ox_prog_t *g, uint32_t banks);
int ox_prog_is_open(const ox_prog_t *g);
void ox_prog_next(const ox_prog_t *g, uint32_t *bank, uint32_t *slot, int32_t by);
int ox_prog_own(const ox_prog_t *g, uint32_t b);
int ox_prog_free(const ox_prog_t *g, uint32_t *bank, uint32_t *slot);
