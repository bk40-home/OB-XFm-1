/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* What the web panel asks of the simulator besides fm1-base's own exports (base/web/emu/emu_web.c includes this at its end; the
 * FM-1 has none of it). web_ox_text needs no boot: the page also runs an app.wasm of its own only for the words. */

/* the words for value q of parameter id, as the FM-1's screen has them; sync: its LFO's SYNC, for a RATE */
__attribute__((used, visibility("default"))) const char *web_ox_text(uint32_t id, uint32_t q, uint32_t sync)
{
    static ox_patch_t p;
    static char b[OX_TEXT];
    b[0] = 0;
    if (id >= OX_NPARAM) return b;
    p.q[OX_P_LFO1_TEMPO_SYNC] = p.q[OX_P_LFO2_TEMPO_SYNC] = sync != 0u;
    p.q[id] = (uint16_t)(q > ox_param[id].steps ? ox_param[id].steps : q);
    ox_text(b, &p, id);
    return b;
}
/* the voices sounding, a bit each */
__attribute__((used, visibility("default"))) uint32_t web_ox_voices(void)
{
    uint32_t i, m = 0;
    for (i = 0; i < OX_VOICES; i++) m |= (synth.voice[i].sounding ? 1u : 0u) << i;
    return m;
}
/* the page on the screen (app/tests: expect view), and whether the port is a controller's (never here: ui/ox_usb.c). For tests/sim_test.mjs */
__attribute__((used, visibility("default"))) int web_ox_view(void) { int v = -1; return app_expect("view", &v) ? v : -1; }
__attribute__((used, visibility("default"))) int web_ox_host(void) { return usb_host; }
