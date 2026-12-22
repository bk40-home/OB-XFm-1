/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* A patch, and its record (docs/PATCHES.md). No FM-1 code: for the Teensy 4.1 as well.
 *
 * A patch is OB-Xf's 104 sound parameters as whole numbers q (0..ox_param[i].steps) plus a name, four HOME knob
 * choices and flags. A knob's value, as OB-Xf has it (0..1), is ox_patch_value; a choice's (choice = 1) q is what
 * OB-Xf's engine makes of it: voices - 1, a mode, a switch, off / on / inverted.
 *
 *   ox_patch_init      OB-Xf's default patch, named "Init"
 *   ox_patch_unpack    a record (a factory one: OX_REC_USED bytes; a user one: OX_REC_SIZE) into a patch
 *   ox_patch_pack      a patch into a record of OX_REC_SIZE bytes (the bytes past OX_REC_USED zero)
 *   ox_patch_value     q / steps, OB-Xf's 0..1 value
 *   ox_factory_get     factory patch k (ox_factory.h: bank b holds [ox_factory_bank_first[b], .._first[b + 1])) */
#pragma once
#include <stdint.h>
#include "ox_params.h"

typedef struct {
    uint16_t q[OX_NPARAM];
    char name[OX_NAME_LEN + 1];      /* printable ASCII, NUL-ended */
    uint8_t home[4];                 /* parameter numbers for HOME's four knobs; OX_HOME_NONE: the firmware's choice */
    uint8_t flags;                   /* OX_FLAG_FAVOURITE */
} ox_patch_t;

void ox_patch_init(ox_patch_t *p);
int ox_patch_unpack(ox_patch_t *p, const uint8_t *rec);   /* 0; -1 empty or another format (p = Init) */
void ox_patch_pack(uint8_t rec[OX_REC_SIZE], const ox_patch_t *p);
float ox_patch_value(const ox_patch_t *p, int i);
int ox_factory_get(ox_patch_t *p, int k);                 /* 0; -1 no such patch (p = Init) */
