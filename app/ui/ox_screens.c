/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* The views, drawn from the state (ox_state.c) with the parts (ox_draw.c, ox_graph.c); and what the screen reader hears of
 * them. Nothing here changes anything the player has. Main loop only. */
static const char *const SECTION[OX_NSECTIONS] = {"LFO", "EDIT", "ENV", "SEL", "GLO", "FX", "SEQ", "ARP"};
static uint32_t k_row[9];

static uint32_t patch_key(void)
{
    uint32_t h = HASH0, i;
    for (i = 0; i < OX_NPARAM; i++) h = hsh(h, patch.q[i]);
    return hsh(h, uni_max);
}
static uint32_t voice_bits(void)
{
    uint32_t i, v = 0;
    for (i = 0; i < OX_VOICES; i++) v |= (synth.voice[i].sounding ? synth.voice[i].gated ? 2u : 1u : 0u) << (2u * i);
    return v;
}
static const char *view_title(void)
{
    if (ui.view >= V_PAGE && ui.view < V_KNOBS) return ox_page[ui.view - V_PAGE].title;
    if (ui.view >= V_ARP) return AR_TITLE[ui.view - V_ARP];
    if (ui.view >= V_SEQ) return SQ_TITLE[ui.view - V_SEQ];
    if (ui.view >= V_FX) return FX_PAGE[ui.view - V_FX].title;
    return ui.view == V_KNOBS ? "HOME KNOBS" : ui.view == V_GLOBAL1 ? "GLOBAL 1" : ui.view == V_GLOBAL2 ? "GLOBAL 2" : ui.view == V_GLOBAL3 ? "GLOBAL 3" : ui.view == V_CPU ? "CPU" : APP_NAME;
}
static void head(void)
{
    const uint32_t s = section_of(ui.view);
    uint32_t v, n = 0, i = 0;
    for (v = V_PAGE; s < OX_NSECTIONS && v < V_END; v++)
        if (section_of(v) == s) { if (v == ui.view) i = n; n++; }
    band_head(s < OX_NSECTIONS ? SECTION[s] : "HOME", T.theme, view_title(), n, i, voice_bits(), OX_VOICES);
}
static void foot(void)
{
    char r[24], *p = r;
    if (ui.msg_t && since(ui.msg_t) < 2500u) { band_foot(ui.msg, T.accent, "", T.dim); return; }
    ui.msg_t = 0;
    if (usb_linked()) p = put(p, "USB ");
    if (plat_ble_connected()) p = put(p, "BT  ");
    if (ox_fx_on() && (ui.view < V_FX || ui.view >= V_SEQ)) p = put(p, "FX  ");
    if (clock_on) p = put(p, "EXT ");
    put(num(p, bpm10() / 10u), " BPM");
    band_foot(patch.name, ui.edited ? T.warn : T.text, r, clock_on ? T.theme : T.dim);
}

/* ---- the cells */
static void cell_param(uint32_t c, uint32_t id)
{
    knob_t k = {.w = K_NONE, .label = ""};
    if (id != OX_NONE) {
        const int32_t top = ox_param[id].steps, q = patch.q[id];
        k.w = (uint8_t)ox_shape(id);
        k.label = ox_label[id];
        k.hot = (uint8_t)hot(c);
        k.off = (uint8_t)!ox_used(&patch, id);
        k.n = (uint8_t)(k.w == OX_W_CHOICE ? top + 1 : 0);
        k.idx = (uint8_t)(k.w == OX_W_CHOICE || k.w == OX_W_SWITCH ? q : 0);
        k.v = sweep(q, top);
        k.c = 1920;
        ox_text(k.val, &patch, id);
        if (ui.view == V_HOME && (id == OX_P_AMP_ENV_RELEASE || id == OX_P_AMP_ENV_ATTACK)) k.label = id == OX_P_AMP_ENV_ATTACK ? "AMP ATT" : "AMP REL";
    }
    band_cell(c, &k);
}
static void cell_choice(uint32_t c, const char *label, uint32_t n, uint32_t idx, const char *val)
{
    knob_t k = {.w = OX_W_CHOICE, .n = (uint8_t)n, .idx = (uint8_t)idx, .hot = (uint8_t)hot(c), .label = label};
    if (n > 15u) { k.w = OX_W_VALUE; k.n = k.idx = 0; k.v = sweep((int32_t)idx, (int32_t)n - 1); }
    put(k.val, val);
    band_cell(c, &k);
}
static void cell_none(uint32_t c) { const knob_t k = {.w = K_NONE, .label = ""}; band_cell(c, &k); }
static void cell_read(uint32_t c, const char *label, uint32_t v, int warn)
{
    knob_t k = {.w = K_READ, .hot = (uint8_t)warn, .label = label};
    num(k.val, v);
    band_cell(c, &k);
}

/* ---- HOME */
static int16_t scope_seen[PW] PLAT_POOL;    /* the capture drawn */
static void name_big(int32_t y)             /* the patch's name: large, or on two lines at a space */
{
    char t[OX_NAME_LEN + 1];
    const uint16_t c = ui.edited ? T.warn : T.text;
    uint32_t i, cut = 0;
    if (text_w(&FONT_M, patch.name) <= PW) { text(PX0, y, PW, &FONT_M, patch.name, c, 0); return; }
    for (i = 0; i <= OX_NAME_LEN; i++) t[i] = patch.name[i];
    for (i = 0; t[i]; i++) {
        if (t[i] != ' ') continue;
        t[i] = 0;
        if (text_w(&FONT_B, t) <= PW) cut = i;
        t[i] = ' ';
    }
    if (text_w(&FONT_B, t) <= PW || !cut) { text(PX0, y + 6, PW, &FONT_B, t, c, 0); return; }
    t[cut] = 0;
    text(PX0, y - 2, PW, &FONT_B, t, c, 0);
    text(PX0, y + 13, PW, &FONT_B, t + cut + 1u, c, 0);
}
static void p_home(void)
{
    char s[40], *p;
    int32_t x, top = 1500;                  /* (a quiet patch still shows its shape: up to x 20) */
    const int32_t y0 = 78, mid = 101;
    name_big(28);
    p = bank_long(s, set.bank);
    p = put(p, "   "); num3(p, set.slot + 1u);
    x = text(PX0, 59, 180, &FONT_XS, s, T.theme, 0);
    if (ui.edited) text(x + 10, 59, 60, &FONT_XS, "EDITED", T.warn, 0);
    if (starred(set.bank, set.slot)) star(PX0 + PW - 8, 66, T.accent);
    rrect(8, y0, 224, 46, 4, T.raised);
    fill(PX0, mid, PW, 1, T.line);
    for (x = 0; x < PW; x++) { const int32_t v = scope_seen[x] < 0 ? -scope_seen[x] : scope_seen[x]; if (v > top) top = v; }
    for (x = 0; x < PW; x++) yv[x] = (int16_t)(mid * 16 - scope_seen[x] * 20 * 16 / top);
    curve(yv, PW, PX0, 24, T.theme, 0);
}
static void v_home(void)
{
    static uint32_t seq, quiet;
    uint32_t k, key = hsh(hsh(hsh(hstr(HASH0, patch.name), (uint32_t)set.bank << 8 | set.slot), ui.edited), (uint32_t)starred(set.bank, set.slot));
    if (scope_n >= PW) {                    /* a capture whole: taken, and the next one asked for */
        for (k = 0; k < PW; k++) scope_seen[k] = scope[k];
        scope_n = 0;
        if (now_voices) { seq++; quiet = 0; }
        else if (quiet < 3u) { quiet++; seq++; }    /* (the last ones: a flat line) */
    }
    head();
    band_panel(hsh(key, seq), ui.fresh ? 0u : 80u, p_home);
    for (k = 0; k < 4u; k++) cell_param(k, knob_id(k));
    foot();
}

/* ---- the patch's pages */
static void p_page(void)
{
    const uint32_t page = ui.view - V_PAGE, g = ox_page[page].graph;
    const uint32_t id = ui.col < 4u && hot(ui.col) ? knob_id(ui.col) : OX_NONE;
    graph(page);
    if (id != OX_NONE && g != OX_G_MIX && g < OX_G_VOICE) {     /* the knob in hand, large */
        char s[OX_TEXT];
        int32_t w = text_w(&FONT_XS, ox_name[id]);
        ox_text(s, &patch, id);
        if (text_w(&FONT_M, s) > w) w = text_w(&FONT_M, s);
        rrect(PX0 - 4, PY0 - 6, w + 10, 44, 4, T.surf);
        text(PX0, PY0 - 5, 200, &FONT_XS, ox_name[id], T.dim, 0);
        text(PX0, PY0 + 10, 200, &FONT_M, s, T.accent, 0);
    }
}
static void v_page(void)
{
    const ox_page_t *pg = &ox_page[ui.view - V_PAGE];
    const int moves = pg->graph <= OX_G_LFO2;       /* the LFO's dot: 12 frames a second */
    uint32_t k;
    head();
    band_panel(hsh(hsh(hsh(patch_key(), ui.view), hot(ui.col) ? ui.col + 1u : 0u), moves ? plat_ms() / 80u : 0u),
               ui.fresh ? 0u : moves ? 80u : 40u, p_page);
    for (k = 0; k < 4u; k++) cell_param(k, pg->id[k]);
    foot();
}

/* ---- the effects' pages */
static void v_fx(void)
{
    static void (*const P[NFX])(void) = {p_fx_mix, p_fx_chorus, p_fx_delay, p_fx_delay, p_fx_reverb, p_fx_reverb};
    uint32_t i, key = hsh(hsh(hsh(HASH0, ui.view), hot(ui.col) ? ui.col + 1u : 0u), fxs.v[OX_FX_DELAY_SYNC] ? bpm10() / 10u : 0u);
    for (i = 0; i < FX_IDS; i++) key = hsh(key, fxs.v[i]);
    head();
    band_panel(key, 0u, P[ui.view - V_FX]);
    for (i = 0; i < 4u; i++) cell_fx(i, fx_id(i));
    foot();
}

/* ---- the sequencer's */
static void v_seq(void)
{
    uint32_t i, key = hsh(hsh(HASH0, ui.view), (uint32_t)seq.run << 24 | (uint32_t)seq.arm << 16 | (uint32_t)seq.counting << 8 | (uint32_t)seq.live);
    roll_make();
    lane_make();
    for (i = 0; i < OX_SEQ_N; i++) key = hsh(key, sqs.v[i]);
    key = hsh(hsh(hsh(key, roll_ver), lane_ver), (uint32_t)(uint8_t)seq.s.t[0].xpose);
    if (seq.live) key = hsh(key, ui.view == V_CLICK ? seq.s.ticks / MV_SEQ_PPQN : (uint32_t)seq.s.t[0].tick * PW / (roll_len ? roll_len : 1u));
    head();
    band_panel(key, ui.fresh ? 0u : 60u, ui.view == V_SEQ ? p_seq : p_click);
    for (i = 0; i < 4u; i++) cell_sq(i, sq_id(i));
    if (seq.run || (ui.msg_t && since(ui.msg_t) < 2500u)) foot();
    else band_foot("PLAY   REC   HOLD REC: CLEAR", T.dim, "", T.dim);
}

/* ---- the arpeggiator's */
static void v_arp(void)
{
    uint32_t i, key = hsh(HASH0, ui.view);
    for (i = 0; i < MV_ARP_N; i++) key = hsh(key, ars.v[i]);
    head();
    band_panel(key, 0u, p_arp);
    for (i = 0; i < 4u; i++) cell_ar(i, ar_id(i));
    if (ui.msg_t && since(ui.msg_t) < 2500u) foot();
    else band_foot("ARP: ON, OFF   HOLD ARP: PAGES", T.dim, "", T.dim);
}

/* ---- GLO's own */
static int home_set(uint32_t k) { return ox_place(patch.home[k]) >= 0; }     /* else the usual one, shown dim */
static void p_knobs(void)
{
    uint32_t k;
    char s[4] = "K1";
    text(PX0 + 2, PY0 - 5, PW, &FONT_XS, "HOME'S KNOBS, SAVED WITH THE PATCH", T.dim, 0);
    for (k = 0; k < 4u; k++) {
        s[1] = (char)('1' + k);
        text(PX0 + 2, 47 + (int32_t)k * 19, 30, &FONT_B, s, T.theme, 0);
        text(PX0 + 32, 47 + (int32_t)k * 19, 185, &FONT_B, ox_name[knob_id(k)], hot(k) ? T.accent : home_set(k) ? T.text : T.dim, 0);
    }
}
static void v_knobs(void)
{
    static const char *const K[4] = {"KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
    uint32_t k, key = hsh(HASH0, hot(ui.col) ? ui.col + 1u : 0u);
    for (k = 0; k < 4u; k++) key = hsh(key, patch.home[k]);
    head();
    band_panel(key, 0u, p_knobs);
    for (k = 0; k < 4u; k++) {
        knob_t c = {.w = OX_W_VALUE, .hot = (uint8_t)hot(k), .label = K[k]};
        c.v = sweep(ox_place(patch.home[k]) + 1, OX_NPARAM - 1);
        put(c.val, ox_label[knob_id(k)]);
        band_cell(k, &c);
    }
    foot();
}
static const char *bt_word(void)
{
    return set.bt_off ? "OFF" : plat_ble_connected() ? "LINKED" : plat_ble_state() == BLE_READY ? "ON" : plat_ble_state() == BLE_FAILED ? "FAILED" : "STARTING";
}
static void setting(uint32_t k, char *v)    /* the value of the view's knob k, in words */
{
    if (ui.view == V_GLOBAL1) {
        if (k == 0u) num(v, bpm10() / 10u);
        else if (k == 1u) put(v, set.clock_int ? "INT" : "AUTO");
        else if (k == 2u) { if (set.midi_ch) num(v, set.midi_ch); else put(v, "ALL"); }
        else if (set.uni) num(v, UNI_MAX[set.uni]);
        else put(v, "OFF");
    } else if (ui.view == V_GLOBAL2) {
        if (k == 0u) put(v, THEMES[set.theme].name);
        else if (k == 1u) put(v, bt_word());
        else if (k == 3u) put(v, ui.banks == BANKS_ALL ? "CLEAR ALL" : ui.banks ? "NEW U1" : "KEEP");
        else { if (set.vel_curve) *v++ = set.vel_curve > 0 ? '+' : '-'; num(v, (uint32_t)(set.vel_curve < 0 ? -set.vel_curve : set.vel_curve)); }
    } else if (ui.view == V_GLOBAL3) put(v, usb_word());
    else put(v, ui.test == 0u ? "OFF" : ui.test == 1u ? "VOICE" : ui.test == 2u ? "+ LFOS" : "+ FX");
}
static const char *setting_name(uint32_t k)
{
    static const char *const G1[4] = {"TEMPO", "CLOCK", "MIDI CH", "UNI MAX"}, *const G2[4] = {"THEME", "BT MIDI", "VEL CURVE", "BANKS"};
    return ui.view == V_GLOBAL1 ? G1[k & 3u] : ui.view == V_GLOBAL2 ? G2[k & 3u] : k ? "" : ui.view == V_GLOBAL3 ? "USB" : "TEST";
}
static void line(uint32_t i, const char *a, const char *b, uint16_t c)
{
    text(PX0 + 2, 30 + (int32_t)i * 19, 90, &FONT_XS, a, T.dim, 0);
    text(PX0 + 76, 29 + (int32_t)i * 19, PW - 76, &FONT_B, b, c, 0);
}
static void p_global(void)
{
    char s[40];
    if (ui.view == V_GLOBAL1) {
        put(num(s, bpm10() / 10u), clock_on ? " BPM, THE CLOCK'S" : " BPM");
        line(0, "TEMPO", s, clock_on ? T.accent : T.text);
        line(1, "CLOCK", set.clock_int ? "ITS OWN ONLY" : "MIDI'S, IF THERE IS ONE", T.text);
        if (set.midi_ch) num(put(s, "CHANNEL "), set.midi_ch); else put(s, "EVERY CHANNEL");
        line(2, "MIDI IN", s, T.text);
        if (set.uni) put(num(s, UNI_MAX[set.uni]), " VOICES A KEY AT MOST"); else put(s, "AS THE PATCH SAYS");
        line(3, "UNISON", s, T.text);
        text(PX0 + 2, 108, PW, &FONT_XS, "TEMPO: LFOS AND EFFECTS IN SYNC", T.dim, 0);
    } else if (ui.view == V_GLOBAL3) {
        line(0, "USB IS FOR", usb_host ? "A CONTROLLER" : "THE COMPUTER", T.text);
        if (usb_host) {
            line(1, "DEVICE", usb_device(), usb_linked() ? T.accent : T.dim);
            text(PX0 + 2, 70, PW, &FONT_XS, "THE CONTROLLER NEEDS ITS OWN POWER:", T.text, 0);
            text(PX0 + 2, 83, PW, &FONT_XS, "A POWERED USB HUB OR ADAPTER", T.text, 0);
        } else text(PX0 + 2, 57, PW, &FONT_XS, "MIDI, USB AUDIO, WEB PAGES, UPDATES", T.text, 0);
        text(PX0 + 2, 108, PW, &FONT_XS, "BACK TO COMPUTER AT EVERY POWER-ON", T.dim, 0);
    } else if (ui.banks) {
        put(num(s, OX_STARTER_N), " NEW PATCHES");
        line(0, "U1", s, T.accent);
        line(1, "U2 TO U8", ui.banks == BANKS_ALL ? "EMPTY" : "KEPT", ui.banks == BANKS_ALL ? T.warn : T.text);
        line(2, "YOUR U1", "ERASED", T.warn);
        line(3, "TO DO IT", ui.banks_t ? "SAVE AGAIN" : "SAVE, TWICE", T.text);
        text(PX0 + 2, 108, PW, &FONT_XS, "SAVE YOUR BANKS IN THE LIBRARY PAGE FIRST", T.dim, 0);
    } else {
        line(0, "THEME", THEMES[set.theme].name, T.theme);
        line(1, "BT MIDI", set.bt_off ? "OFF" : plat_ble_connected() ? "LINKED" : plat_ble_state() == BLE_READY ? "ON, WAITING" : bt_word(), plat_ble_connected() ? T.accent : T.text);
        line(2, "VELOCITY", set.vel_curve ? set.vel_curve > 0 ? "127 HARDER TO REACH" : "127 EASIER TO REACH" : "AS MEASURED", T.text);
        num(s, last_vel);
        line(3, "LAST KEY", last_vel ? s : "-", T.accent);
    }
}
static void v_global(void)
{
    uint32_t key = hsh(hsh(hsh(HASH0, ui.view), bpm10() / 10u), clock_on), k, i;
    const uint8_t *b = (const uint8_t *)&set;
    char v[4][12];
    for (i = 4; i < 12u; i++) key = hsh(key, b[i]);
    key = hsh(hsh(key, ui.banks), ui.banks_t);
    key = hsh(hsh(hsh(key, (uint32_t)plat_ble_state()), (uint32_t)plat_ble_connected()), last_vel);
    if (ui.view == V_GLOBAL3) key = hsh(hstr(key, usb_device()), usb_host);
    head();
    band_panel(key, 0u, p_global);
    for (k = 0; k < 4u; k++) { v[k][0] = 0; if (setting_name(k)[0]) setting(k, v[k]); }
    if (ui.view == V_GLOBAL1) {
        cell_choice(0, "TEMPO", TEMPO_HI - TEMPO_LO + 1u > 255u ? 255u : TEMPO_HI - TEMPO_LO + 1u, (uint32_t)clamp((int32_t)(bpm10() / 10u) - (int32_t)TEMPO_LO, 0, 270) * 254u / (TEMPO_HI - TEMPO_LO), v[0]);
        cell_choice(1, "CLOCK", 2, set.clock_int, v[1]);
        cell_choice(2, "MIDI CH", 17, set.midi_ch, v[2]);
        cell_choice(3, "UNI MAX", sizeof UNI_MAX, set.uni, v[3]);
    } else if (ui.view == V_GLOBAL3) {
        cell_choice(0, "USB", 2, usb_host, v[0]);
        for (k = 1; k < 4u; k++) cell_param(k, OX_NONE);
    } else {
        cell_choice(0, "THEME", NTHEMES, set.theme, v[0]);
        cell_choice(1, "BT MIDI", 2, !set.bt_off, v[1]);
        cell_choice(2, "VEL CURVE", 11, (uint32_t)(set.vel_curve + 5), v[2]);
        cell_choice(3, "BANKS", NBANKS, ui.banks, v[3]);
    }
    foot();
}

/* ---- the CPU, and its test */
#define LOADS (PW / 2)
static uint8_t loads[LOADS];                /* the dearest block of each 80 ms, %, the newest last */
static uint32_t loops;                      /* the main loop's passes a second */
static void p_cpu(void)
{
    char s[64], *p;
    int32_t x;
    const int bad_ = now_left || plat_xruns();
    for (x = 0; x < 3; x++) {               /* 100, 60 (what we aim to stay under), 0 */
        static const uint8_t AT[3] = {100, 60, 0};
        fill(PX0, 86 - AT[x] / 2, PW - 22, 1, x == 1 ? T.line : T.grid);
        num(s, AT[x]);
        text(PX0 + PW, 79 - AT[x] / 2, 20, &FONT_XS, s, T.dim, 2);
    }
    for (x = 0; x < LOADS - 11; x++) {
        const uint32_t v = loads[x + 11] > 100u ? 100u : loads[x + 11];
        fill(PX0 + 2 * x, 86 - (int32_t)v / 2, 2, (int32_t)v / 2, v > 60u ? T.warn : T.theme);
    }
    p = put(s, plat_cpu2_gave_up() || !two_cores ? "1 CORE" : "2 CORES");
    p = put(p, "   XRUNS "); p = num(p, plat_xruns());
    p = put(p, "   LEFT OUT "); num(p, now_left);
    text(PX0, 92, PW, &FONT_XS, s, bad_ ? T.warn : T.text, 0);
    p = put(s, "C1 STACK "); p = num(p, plat_cpu2_stack());
    p = put(p, "   LOOP "); p = num(p, loops);
    p = put(p, "/S   BT "); put(p, bt_word());
    text(PX0, 107, PW, &FONT_XS, s, T.dim, 0);
}
static void v_cpu(void)
{
    static uint32_t t;
    const uint32_t now = plat_ms();
    uint32_t i;
    char v[12];
    if (now - t >= 80u) {
        t = now;
        for (i = 0; i + 1u < LOADS; i++) loads[i] = loads[i + 1u];
        loads[LOADS - 1] = (uint8_t)load_take();
    }
    head();
    band_panel(hsh(HASH0, t), 0u, p_cpu);
    setting(0, v);
    cell_choice(0, "TEST", 4, ui.test, v);
    cell_read(1, "CPU %", (cpu_avg + 5u) / 10u, cpu_avg >= 600u);
    cell_read(2, "PEAK %", (peak_held + 5u) / 10u, peak_held >= 870u);
    cell_read(3, "VOICES", now_voices, 0);
    foot();
}

/* ---- the list: nine rows over another view after PRESET; opened by HOME, seven and what the knobs do */
static void list_cell(uint32_t c, const char *label, const char *val, int on)
{
    const int32_t x = 60 * (int32_t)c + 30;
    if (c) fill(60 * (int32_t)c, 6, 1, 28, T.grid);
    text(x, 3, 58, &FONT_XS, label, T.dim, 1);
    text(x, 18, 58, text_w(&FONT_B, val) <= 56 ? &FONT_B : &FONT_XS, val, !on ? T.dim : hot(c) ? T.accent : T.text, 1);
}
static int32_t br_top;                      /* the list's first row on the screen */
static void v_bank(int over)
{
    static uint32_t k_bar, k_strip;
    const int32_t rows = over ? 9 : 7, h = 22 * rows, at = ui.br_pos < 0 ? 0 : ui.br_pos;
    const int user = set.br_src >= SRC_USER;
    char s[32], name[OX_NAME_LEN + 1];
    uint32_t b = set.bank, sl = set.slot, key;
    int32_t r;
    if (user) num(put(s, "USER "), set.br_src - (uint32_t)SRC_USER + 1u);
    else put(s, set.br_src == SRC_FAVS ? "FAVOURITES" : set.br_cat ? cat_name() : "All patches");
    band_head("LIST", T.theme, s, 0, 0, voice_bits(), OX_VOICES);
    br_top = clamp(at - rows / 2, 0, (int32_t)br_n > rows ? (int32_t)br_n - rows : 0);    /* the cursor in the middle, but at the ends */
    for (r = 0; r < rows; r++) {
        uint32_t *const kr = &k_row[r];
        const int in = br_at(br_top + r, &b, &sl), full = in && ox_prog_name(&prog, b, sl, name) == 0;
        const int cur = br_top + r == ui.br_pos, playing = in && b == set.bank && sl == set.slot, st = in && starred(b, sl);
        key = hsh(hsh(hsh(hstr(HASH0, full ? name : ""), b << 8 | sl), (uint32_t)in << 4 | (uint32_t)full << 3 | (uint32_t)cur << 2 | (uint32_t)playing << 1 | (uint32_t)st), br_n);
        if (key == *kr) continue;
        *kr = key;
        cv_begin(234, 22, T.bg);            /* (the bar beside it stays) */
        if (in) {
            const int32_t x = user ? 36 : 52;
            if (cur) rframe(4, 1, 226, 20, 4, T.theme, T.fill);
            if (playing) fill(1, 5, 2, 12, T.accent);
            if (user) num3(s, sl + 1u); else place(s, b, sl);
            text(9, 4, 44, &FONT_XS, s, cur ? T.theme : T.dim, 0);
            if (full) text(x, 3, (st ? 208 : 224) - x, &FONT_B, name, T.text, 0);
            else text(x, 4, 150, &FONT_XS, cur ? "empty: the Init patch" : "empty", cur ? T.dim : T.line, 0);
            if (st) star(219, 11, T.accent);
        } else if (!br_n && r == rows / 2) text(117, 4, 220, &FONT_XS, "No favourites yet: STAR a patch", T.dim, 1);
        cv_blit(0, 25u + (uint32_t)r * 22u);
    }
    r = br_n > 1u ? at * (h - 26) / ((int32_t)br_n - 1) : 0;
    if (ui.fresh || k_bar != (uint32_t)r) {
        k_bar = (uint32_t)r;
        cv_begin(4, (uint32_t)h, T.bg);
        fill(0, 0, 3, h, T.surf);
        fill(0, r, 3, 26, T.dim);
        cv_blit(235, 25);
    }
    if (!over) {
        char src[8];
        int st;
        b = set.bank; sl = set.slot;
        br_at(ui.br_pos, &b, &sl);
        st = starred(b, sl);
        src_name(src);
        key = hsh(hsh(hstr(HASH0, src), (uint32_t)set.br_cat << 8 | (uint32_t)ui.br_side << 1 | (uint32_t)st), ui.col < 4u && hot(ui.col) ? ui.col : 4u);
        if (ui.fresh || k_strip != key) {
            k_strip = key;
            cv_begin(240, 38, T.surf);
            list_cell(0, "SOURCE", src, 1);
            list_cell(1, "CATEGORY", set.br_src == SRC_ALL ? cat_name() : "-", set.br_src == SRC_ALL);
            list_cell(2, "STAR", st ? "ON" : "OFF", st);
            list_cell(3, "BACK", ui.br_side == 2u ? "BEFORE" : ui.br_side ? "NOW" : "-", ui.br_side != 0u);
            cv_blit(0, 182);
        }
    }
    if (ui.msg_t && since(ui.msg_t) < 2500u) { band_foot(ui.msg, T.accent, "", T.dim); return; }
    ui.msg_t = 0;
    s[0] = 0;
    if (ui.br_pos >= 0) put(num(s, (uint32_t)ui.br_pos + 1u), " OF ");
    for (r = 0; s[r]; r++) {}
    num(s + r, br_n);
    band_foot(over ? "HOME: STAY IN THE LIST" : "HOME: CLOSE", T.dim, s, T.dim);
}

/* ---- SAVE */
static void p_save(void)
{
    char s[48], *p;
    uint32_t i;
    for (i = 0; i < OX_NAME_LEN; i++) {     /* two rows of 16, a cell a character */
        const int32_t x = 8 + (int32_t)(i & 15u) * 14, y = 28 + (int32_t)(i >> 4) * 23;
        const int cur = i == ui.sv_pos;
        const char c[2] = {ui.sv_name[i], 0};
        if (cur) fill(x, y, 13, 20, T.raised);
        fill(x + 1, y + 18, 11, cur ? 2 : 1, cur ? T.accent : T.line);
        if (c[0] != ' ') text(x + 6, y + 1, 14, &FONT_B, c, cur ? T.accent : T.text, 1);
    }
    p = put(s, "TO  "); place(p, ui.sv_bank, ui.sv_slot);
    text(120, 78, 220, &FONT_B, s, T.theme, 1);
    p = put(s, "REPLACES  ");
    if (ox_prog_name(&prog, ui.sv_bank, ui.sv_slot, p)) text(120, 98, 220, &FONT_XS, "AN EMPTY SLOT", T.dim, 1);
    else text(120, 98, 220, &FONT_XS, s, T.warn, 1);
}
static uint32_t char_at(char c) { uint32_t i; for (i = 0; i < NCHARS && CHARS[i] != c; i++) {} return i < NCHARS ? i : 0u; }
static void v_save(void)
{
    char s[8];
    band_head("SAVE", T.warn, "SAVE", 0, 0, voice_bits(), OX_VOICES);
    band_panel(hsh(hsh(hstr(HASH0, ui.sv_name), ui.sv_bank << 8 | ui.sv_slot), ui.sv_pos), 0u, p_save);
    bank_short(s, ui.sv_bank); cell_choice(0, "BANK", OX_USER_BANKS, ui.sv_bank - OX_FACTORY_BANKS, s);
    num3(s, ui.sv_slot + 1u); cell_choice(1, "SLOT", OX_SLOTS, ui.sv_slot, s);
    num(s, ui.sv_pos + 1u); cell_choice(2, "CURSOR", OX_NAME_LEN, ui.sv_pos, s);
    s[0] = ui.sv_name[ui.sv_pos]; s[1] = 0;
    cell_choice(3, "CHAR", NCHARS, char_at(s[0]), s[0] == ' ' ? "SPACE" : s);
    band_foot("SAVE: WRITE IT", T.accent, "ANOTHER BUTTON: LEAVE", T.dim);
}

/* ---- everything */
static int news_on(void);                   /* (ox_news.c) */
static void v_news(void);
static void news_say(void);
static void draw(void)
{
    static int was;
    const int over = br_over();
    if (over != was) { was = over; ui.fresh = 1; }
    if (ui.fresh) { uint32_t i; screen_new(); for (i = 0; i < 9u; i++) k_row[i] = 0; }
    if (news_on()) v_news();
    else if (over || ui.view == V_BANK) v_bank(over);
    else if (ui.view == V_HOME) v_home();
    else if (ui.view >= V_ARP) v_arp();
    else if (ui.view >= V_SEQ) v_seq();
    else if (ui.view >= V_FX) v_fx();
    else if (ui.view < V_KNOBS) v_page();
    else if (ui.view == V_KNOBS) v_knobs();
    else if (ui.view < V_CPU) v_global();
    else if (ui.view == V_CPU) v_cpu();
    else v_save();
    ui.fresh = 0;
}

static void view_say(void)                  /* the view and its knobs, for the screen reader */
{
    char t[ANN_MAX], *p = t, v[OX_TEXT + 4];
    uint32_t k;
    if (!ann_on()) return;
    if (news_on()) { news_say(); return; }
    if (section_of(ui.view) < OX_NSECTIONS) { p = put(p, SECTION[section_of(ui.view)]); p = put(p, ", "); }
    if (ui.view == V_BANK) { p = src_name(put(p, "PATCH LIST, ")); p = put(p, ", "); if (set.br_src == SRC_ALL) { p = put(p, cat_name()); p = put(p, ", "); } p = put(p, patch.name); }
    else if (ui.view == V_SAVE) p = place(put(p, "SAVE TO "), ui.sv_bank, ui.sv_slot);
    else if (ui.view == V_HOME) { p = put(p, "HOME, "); p = put(p, patch.name); p = put(p, ", "); p = place(p, set.bank, set.slot); if (ui.edited) p = put(p, ", EDITED"); }
    else p = put(p, view_title());
    for (k = 0; k < 4u && p < t + ANN_MAX - 44u; k++) {
        const uint32_t id = knob_id(k);
        if (ui.view == V_KNOBS) { p = num(put(p, ", KNOB "), k + 1u); p = put(p, home_set(k) ? " " : " USUAL "); p = put(p, ox_name[knob_id(k)]); }
        else if (id != OX_NONE) { ox_text(v, &patch, id); p = put(p, ", "); p = put(p, ox_name[id]); p = put(p, " "); p = put(p, v); }
        else if (fx_id(k) != OX_NONE) { fx_text(v, fx_id(k)); p = put(p, ", "); p = put(p, FX_NAME[fx_id(k)]); p = put(p, " "); p = put(p, v); }
        else if (sq_id(k) != OX_NONE) { sq_text(v, sq_id(k)); p = put(p, ", "); p = put(p, SQ_LABEL[sq_id(k)]); p = put(p, " "); p = put(p, v); }
        else if (ar_id(k) != OX_NONE) { ar_text(v, ar_id(k)); p = put(p, ", "); p = put(p, AR_LABEL[ar_id(k)]); p = put(p, " "); p = put(p, v); }
        else if (ui.view >= V_GLOBAL1 && ui.view <= V_CPU && setting_name(k)[0]) { setting(k, v); p = put(p, ", "); p = put(p, setting_name(k)); p = put(p, " "); p = put(p, v); }
    }
    ann_say(t, 0, ANN_NOW);
}
