/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* For tools/gen_panel.py: the parameters as the firmware says them (app/ui/ox_pages), a line each, tabs between:
 *   number  label  name  shape  then, a choice: its values' words */
#include <stdio.h>
#include "ox_pages.h"

int main(void)
{
    uint32_t i, q;
    for (i = 0; i < OX_NPARAM; i++) {
        printf("%u\t%s\t%s\t%u", (unsigned)i, ox_label[i], ox_name[i], (unsigned)ox_shape(i));
        for (q = 0; ox_param[i].choice && q <= ox_param[i].steps; q++) {
            ox_patch_t p;
            char b[OX_TEXT];
            ox_patch_init(&p);
            p.q[i] = (uint16_t)q;
            ox_text(b, &p, i);
            printf("\t%s", b);
        }
        printf("\n");
    }
    return 0;
}
