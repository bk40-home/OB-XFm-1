/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The CPU page's figures to the computer, over USB-MIDI (tools/cpu.py asks). SysEx, F0 7D 4F 58 cmd .. F7 ("OX"):
 *   computer    1            the figures, please
 *               2 t          the CPU page and its test: 0 off, 1 the voice, 2 and the LFOs, 3 and the effects
 *               3 on         Bluetooth on or off (GLOBAL 2's setting, and kept as it is)
 *               4            the held peak starts again
 *   FM-1        64 text      the answer to each: "name=value name=value ..", ASCII; cpu, peak and fx (the effects' part of cpu, the dearest block lately) in 0.1 %
 * Nothing is sent unasked. 16 to 20: the library page's (ox_library.c); 21 to 24: the web panel's (ox_link.c). Main loop only. */
static char *pair(char *p, const char *name, uint32_t v) { p = put(p, name); *p++ = '='; p = num(p, v); return put(p, " "); }

int app_sysex(const uint8_t *d, uint32_t n)     /* (plat.h APP_SYSEX: the bytes between F0 and F7) */
{
    char f[288], *p = f;
    if (n < 4u || d[0] != 0x7Du || d[1] != 0x4Fu || d[2] != 0x58u) return 0;
    if (d[3] >= LIB_WHO && d[3] <= LIB_PLAY) return lib_sysex(d + 3, n - 3u);
    if (d[3] >= LINK_ON && d[3] <= LINK_LIST) return link_sysex(d + 3, n - 3u);
    if (d[3] < 1u || d[3] > 4u) return 0;
    if (d[3] == 2u && n == 5u && d[4] <= 3u) {
        if (ui.view != V_CPU) view_set(V_CPU);
        test_set(d[4]);
    } else if (d[3] == 3u && n == 5u && d[4] <= 1u) bt_set((int)d[4]);
    else if (d[3] == 4u) peak_reset();
    else if (d[3] != 1u) return 1;
    *p++ = (char)0xF0; *p++ = 0x7D; *p++ = 0x4F; *p++ = 0x58; *p++ = 64;
#ifdef FM1B_BUILD
    p = pair(p, "build", FM1B_BUILD);
#endif
    p = pair(p, "ms", plat_ms());
    p = pair(p, "cpu", cpu_avg);
    p = pair(p, "peak", peak_held);
    p = pair(p, "fx", fx_ticks / (BUDGET / 1000u));
    p = pair(p, "voices", now_voices);
    p = pair(p, "xruns", plat_xruns());
    p = pair(p, "left", now_left);
    p = pair(p, "cores", plat_cpu2_gave_up() || !two_cores ? 1u : 2u);
    p = pair(p, "stack", plat_cpu2_stack());
    p = pair(p, "loop", loops);
    p = pair(p, "test", ui.test);
    p = pair(p, "bt", (uint32_t)plat_ble_state());
    p = pair(p, "linked", (uint32_t)plat_ble_connected());
    p = pair(p, "btin", plat_midi_count(PORT_BLE, 0));
    p[-1] = (char)0xF7;                         /* (over the last space) */
    plat_sysex_send((const uint8_t *)f, (uint32_t)(p - f));
    return 1;
}
