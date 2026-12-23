/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Kris Bishop (bk40-home). The values' ranges and words from OB-Xf's src/parameter/ParameterList.h and
 * src/core/Constants.h (Copyright 2013-2025 by its authors and the Surge Synth Team's contributors). */
/* OB-Xf's parameters as pages of four knobs: which are together, what they are called, how a value reads (as in the plugin).
 * No FM-1 code, no drawing: the screens, the cheat sheet and the web page all take it from here.
 *
 *   ox_page[0 .. OX_NPAGES - 1]      a section's pages follow each other
 *   ox_label[id] / ox_name[id]       short, for under a knob / whole, for a list and the screen reader
 *   ox_text(b, &p, id)               patch p's value of id, as the plugin says it (16 bytes at most with the 0)
 *   ox_shape(id)                     how a knob of it is drawn, OX_W_*
 *   ox_used(&p, id)                  0: it does nothing in this patch as its other switches are
 *   ox_turn(&p, id, by, fine)        by steps of the knob (1 % of its travel, or a semitone), fine: the smallest there is;
 *                                    1: it changed
 *   ox_nth(n) / ox_place(id)         the parameters in the pages' order: number n (-1: no such) and back */
#pragma once
#include <stdint.h>
#include "ox_patch.h"

#define OX_TEXT 16
#define OX_NONE 0xFFu                       /* no knob in this place */

enum { OX_S_LFO, OX_S_EDIT, OX_S_ENV, OX_S_SEL, OX_S_GLO, OX_S_FX, OX_S_SEQ, OX_S_ARP, OX_NSECTIONS };     /* (the last three have no page of a patch's) */
enum { OX_G_LFO1, OX_G_LFO2, OX_G_VIB, OX_G_OSC1, OX_G_OSC2, OX_G_MOD, OX_G_MIX, OX_G_FILTER, OX_G_FENV, OX_G_AENV, OX_G_VOICE,
       OX_G_BEND, OX_G_SLOP, OX_G_PAN };    /* a page's picture */
enum { OX_W_VALUE, OX_W_CENTRE, OX_W_CHOICE, OX_W_SWITCH };

typedef struct {
    uint8_t section, graph;
    const char *title;
    uint8_t id[4];
} ox_page_t;

#define OX_NPAGES 30
extern const ox_page_t ox_page[OX_NPAGES];
extern const char *const ox_label[OX_NPARAM];
extern const char *const ox_name[OX_NPARAM];

void ox_text(char b[OX_TEXT], const ox_patch_t *p, uint32_t id);
uint32_t ox_shape(uint32_t id);
int ox_used(const ox_patch_t *p, uint32_t id);
int ox_turn(ox_patch_t *p, uint32_t id, int32_t by, int fine);
int32_t ox_nth(int32_t n);
int32_t ox_place(uint32_t id);
