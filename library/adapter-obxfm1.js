/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kris Bishop (bk40-home).
 * OB-X FM-1's adapter for the fm1-kit library page (fm1-kit/library/adapters/README.md says what an adapter gives).
 *   files   OB-Xf's .fxp, read as tools/patch/fxp.py reads them; OB-Xd's .fxp and .fxb, converted as OB-Xf's own
 *           ObxdImporter.cpp does (Copyright 2013-2025 the OB-Xf authors, GPL-3.0-or-later; at d7b28e5)
 *   wire    app/ui/ox_library.c's SysEx
 *   panel   Edit on the web panel, and its Keep in library (docs/panel/library.js has the panel's side and says what the messages are)
 * A patch: {name, q: the 104 whole numbers the FM-1 keeps, home, fav} and, from a file, what the FM-1 has no room for and
 * a saved .fxp gets back: v (OB-Xf's own 0..1 values), m (author, license, category, project), vm (matrix rows), xd (1:
 * it came from OB-Xd).
 * Needs FK_DATA (tools/gen_library_page.py): {params: [[id, rule, steps, default, k]], rec, factory: [{name, recs, m}]}. */
(function (G) {
  "use strict";
  const FK = G.FK, D = G.FK_DATA, P = D.params, R = D.rec, NP = P.length, f32 = Math.fround;
  const AT = {};
  P.forEach((p, i) => { AT[p[0]] = i; });
  const VERSION = "2025-12-13";                /* OB-Xf's streaming version (fxp.py CURRENT_VERSION) */
  const clamp = (v, lo, hi) => Math.max(lo, Math.min(hi, v));

  /* ---- OB-Xf's 0..1 value to the FM-1's whole number and back (tools/patch/ox_params.py) */
  const halfAway = x => x >= 0 ? Math.floor(x + 0.5) : -Math.floor(-x + 0.5);
  const halfEven = x => { const f = Math.floor(x), d = x - f; return d > 0.5 || (d === 0.5 && f % 2) ? f + 1 : f; };
  function toQ(i, v) {
    const [, rule, n, , k] = P[i];
    if (rule === "q") return Math.floor(clamp(v, 0, 1) * n + 0.5);
    v = f32(v);
    switch (rule) {
      case "ge": return v >= 0.5 ? 1 : 0;
      case "gt": return v > 0.5 ? 1 : 0;
      case "floor": return clamp(Math.trunc(f32(v * k)), 0, n);
      case "round": return clamp(halfEven(f32(v * n)), 0, n);
      case "transp": return clamp(halfEven(f32(f32(f32(v * 2) - 1) * 24)) + 24, 0, 48);
      case "thirds": return v < f32(1 / 3) ? 0 : v < f32(2 / 3) ? 1 : 2;
      case "tri": return clamp(halfAway(f32(v * 2)), 0, 2);
    }
    throw new Error("rule " + rule);
  }
  const toV = (i, q) => f32(q / P[i][2]);
  const defaults = () => P.map(p => f32(p[3]));
  const cleanName = s => Array.from(String(s)).map(c => c >= " " && c <= "~" ? c : "?").join("").slice(0, R.name).trimEnd();
  const homeOf = p => { const h = (p && p.home) || []; return [0, 1, 2, 3].map(k => Number.isInteger(h[k]) && h[k] >= 0 && h[k] < NP ? h[k] : 0xFF); };
  function patchOf(v, name, m) {
    return {name: cleanName(name) || "Untitled", q: v.map((x, i) => toQ(i, x)), home: homeOf(null), fav: false, v, m: m || {}, vm: []};
  }

  /* ---- the record (docs/PATCHES.md) */
  const BITS = P.map(p => Math.max(1, 32 - Math.clz32(p[2])));
  function pack(p) {
    const r = new Uint8Array(R.size);
    r[0] = R.version;
    r[1] = p.fav ? 1 : 0;
    for (let i = 0; i < p.name.length && i < R.name; i++) r[2 + i] = p.name.charCodeAt(i);
    homeOf(p).forEach((h, k) => { r[R.home + k] = h; });
    let acc = 0, n = 0, o = R.params;
    P.forEach((x, i) => {
      acc |= clamp(p.q[i], 0, x[2]) << n;
      n += BITS[i];
      while (n >= 8) { r[o++] = acc & 255; acc >>>= 8; n -= 8; }
    });
    if (n) r[o] = acc & 255;
    return r;
  }
  function unpack(r) {
    if (!r || r[0] !== R.version) return null;
    let name = "", acc = 0, n = 0, o = R.params;
    for (let i = 0; i < R.name && r[2 + i]; i++) name += String.fromCharCode(r[2 + i]);
    const q = P.map((x, i) => {
      while (n < BITS[i]) { acc |= r[o++] << n; n += 8; }
      const v = acc & ((1 << BITS[i]) - 1);
      acc >>>= BITS[i]; n -= BITS[i];
      return Math.min(v, x[2]);
    });
    return {name: cleanName(name), q, home: homeOf({home: Array.from(r.slice(R.home, R.home + 4))}), fav: !!(r[1] & 1), v: null, m: {}, vm: []};
  }

  /* ---- XML, as far as JUCE writes it: elements and attributes. -> {tag, a: {name: text}, kids: []} or null */
  const ENT = {amp: "&", lt: "<", gt: ">", quot: '"', apos: "'"};
  const unent = s => s.replace(/&(#x[0-9a-f]+|#\d+|\w+);/gi, (all, e) => {
    if (e[0] !== "#") return ENT[e] || all;
    const c = /^#x/i.test(e) ? parseInt(e.slice(2), 16) : +e.slice(1);
    return c > 0 && c < 0x110000 ? String.fromCodePoint(c) : "?";
  });
  const ent = s => String(s).replace(/[&<>"\u0000-\u001f]/g, c => ({"&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;"})[c] || "&#" + c.charCodeAt(0) + ";");
  function xml(text) {
    const top = {tag: "", a: {}, kids: []}, open = [top];
    const re = /<!--[\s\S]*?-->|<[?!][^>]*>|<\/([\w.:-]+)\s*>|<([\w.:-]+)((?:\s+[\w.:-]+\s*=\s*(?:"[^"]*"|'[^']*'))*)\s*(\/?)>/g;
    for (let m; (m = re.exec(text));) {
      if (m[1]) { if (open.length < 2 || open.pop().tag !== m[1]) return null; continue; }
      if (!m[2]) continue;
      const e = {tag: m[2], a: Object.create(null), kids: []};
      for (const x of m[3].matchAll(/([\w.:-]+)\s*=\s*(?:"([^"]*)"|'([^']*)')/g)) e.a[x[1]] = unent(x[2] !== undefined ? x[2] : x[3]);
      open[open.length - 1].kids.push(e);
      if (!m[4]) open.push(e);
    }
    return open.length === 1 && top.kids.length === 1 ? top.kids[0] : null;
  }
  const num = (s, or) => { const v = parseFloat(s); return Number.isFinite(v) ? v : or; };

  /* ---- the file round it: "CcnK" .. kind, fxID, a chunk (JUCE's copyXmlToBinary: "VC2!", length, the XML) */
  const word = (b, at) => String.fromCharCode(...b.subarray(at, at + 4));
  function open(b) {                           /* -> {id, bank, e} or null */
    const view = new DataView(b.buffer, b.byteOffset, b.byteLength);
    let id = "", bank = false, c = b;
    if (b.length > 4 && word(b, 0) === "CcnK") {
      const kind = word(b, 8), at = kind === "FPCh" ? 56 : kind === "FBCh" ? 156 : 0;
      if (!at || b.length < at + 4) return null;
      id = word(b, 16);
      bank = kind === "FBCh";
      const n = view.getInt32(at);
      if (n < 0 || at + 4 + n > b.length) return null;
      c = b.subarray(at + 4, at + 4 + n);
    }
    if (c.length > 8 && word(c, 0) === "VC2!") c = c.subarray(8, 8 + new DataView(c.buffer, c.byteOffset).getUint32(4, true));
    const z = c.indexOf(0), e = xml(new TextDecoder().decode(z < 0 ? c : c.subarray(0, z)));
    return e && {id, bank, e};
  }

  /* ---- OB-Xf's patch (state/StateManager.cpp populateProgramFromXml) */
  const versionOf = s => /^\d{4}-\d{2}-\d{2}$/.test(s) ? parseInt(s.replace(/-/g, ""), 16) : 0;
  function fromXf(e) {
    const v = defaults(), old = versionOf(e.a["ob-xf_version"] || "") < 0x20251213;
    P.forEach((p, i) => {
      if (e.a[p[0]] !== undefined) v[i] = f32(num(e.a[p[0]], v[i]));
      if (old && p[0] === "UnisonVoices") v[i] = f32(clamp(halfAway(f32(v[i] * 7)), 0, 7) / 31);     /* (the 8-pan scale) */
    });
    const p = patchOf(v, e.a.programName === undefined ? "Init" : e.a.programName,
                      {author: e.a.author || "", license: e.a.license || "", category: e.a.category || "", project: e.a.project || ""});
    const vm = e.kids.find(k => k.tag === "VoiceMatrix");
    p.vm = vm ? vm.kids.map(r => [num(r.a.idx, -1), r.a.source || "", r.a.target || "", num(r.a.depth, 0)]) : [];
    /* ours, which OB-Xf passes over: HOME's knobs and the star of a patch that has been on an FM-1 */
    if (e.a.fm1_home) p.home = homeOf({home: e.a.fm1_home.split(",").map(Number)});
    p.fav = e.a.fm1_fav === "1";
    return p;
  }
  function writeFxp(p) {
    const m = p.m || {}, v = p.v || p.q.map((q, i) => toV(i, q));
    const a = [["ob-xf_version", VERSION], ...P.map((x, i) => [x[0], String(v[i])]), ["voiceCount", "32"], ["programName", p.name],
               ["author", m.author || ""], ["license", m.license || ""], ["category", m.category || ""], ["project", m.project || ""]];
    if (homeOf(p).some(h => h !== 0xFF)) a.push(["fm1_home", homeOf(p).join(",")]);
    if (p.fav) a.push(["fm1_fav", "1"]);
    const rows = (p.vm || []).map(r => `<row idx="${r[0]}" source="${ent(r[1])}" target="${ent(r[2])}" depth="${r[3]}"/>`).join("");
    const text = new TextEncoder().encode('<?xml version="1.0" encoding="UTF-8"?>\n\n<OB-Xf ' + a.map(([k, x]) => k + '="' + ent(x) + '"').join(" ") +
      (rows ? "><VoiceMatrix>" + rows + "</VoiceMatrix></OB-Xf>\n" : "/>\n"));
    const n = 8 + text.length + 1, b = new Uint8Array(60 + n), d = new DataView(b.buffer);
    const put = (at, s) => { for (let i = 0; i < s.length; i++) b[at + i] = s.charCodeAt(i); };
    put(0, "CcnK"); put(8, "FPCh"); d.setInt32(12, 1); put(16, "OBXf"); d.setInt32(20, 1); d.setInt32(24, 1, true);
    put(28, p.name.slice(0, 27)); d.setInt32(56, n);
    put(60, "VC2!"); d.setUint32(64, text.length, true); b.set(text, 68);
    return b;
  }

  /* ---- OB-Xd's program (ObxdImporter.cpp translateProgramFromXml): attributes Val_<n>, or <n> in the oldest files */
  const xdLog = (p, lo, hi, r) => f32((Math.exp(p * Math.log(r + 1)) - 1) / r * (hi - lo) + lo);
  const xfLog = (y, lo, hi, r) => { const t = r * (y - lo) / (hi - lo) + 1; return t <= 0 ? 0 : f32(clamp(Math.log(t) / Math.log(r + 1), 0, 1)); };
  const SYNC = [1, 4, 5, 7, 10, 11, 13, 15, 16];       /* its 9 synced rates among OB-Xf's 21 */
  /* Voices. OB-Xf: with voiceCount, 1 + round(v * 31); without it (old 8-voice files) v / 4 first.
     Not in OB-Xf: banks exported by discoDSP's OB-Xd for iOS have no voiceCount yet hold voices / 32 (0.25 = 8, 1/32 = 1).
     Read as old files they gave 2 voices. Told apart by the value: on the 1/32 grid and off the 1/7 one (only 0 and 1 are on both). */
  const onGrid = (v, n) => Math.abs(v * n - Math.round(v * n)) < 1e-4;
  function xdVoices(e, v) {
    if (e.a.voiceCount === undefined && onGrid(v, 32) && !onGrid(v, 7)) return clamp(Math.round(v * 32), 1, 32);
    return clamp(Math.trunc(f32(halfAway(f32((e.a.voiceCount !== undefined ? v : f32(v * 0.25)) * 31)) - 0.000001)) + 1, 1, 32);
  }
  function fromXd(e) {
    const v = defaults();
    const val = k => f32(num(e.a["Val_" + k] !== undefined ? e.a["Val_" + k] : e.a[k], 0));
    const set = (id, x) => { v[AT[id]] = f32(x); };
    set("Osc2Keytrack", 1);
    for (const id of ["EnvToPitchInvert", "EnvToPWInvert", "RingModMix", "NoiseColor", "Filter4PoleXpander", "FilterXpanderMode", "AmpEnvAttackCurve",
                      "FilterEnvAttackCurve", "LFO1PW", "LFO1ToVolume", "VibratoWave"]) set(id, 0);
    const sync = val(72) > 0.5, step = val(32) > 0.5, transpose = Math.trunc(halfAway(f32(val(5) * 4)) + 1);
    set("Volume", val(2));
    set("Tune", val(4));
    set("Transpose", clamp(transpose, 0, 4) * 0.25);
    const voices = xdVoices(e, val(3));
    set("Polyphony", (voices - 1 + 0.5) / 32);
    set("HQMode", val(47));
    set("PitchBendUp", (val(6) > 0.5 ? 12 : 2) / 48);
    set("PitchBendDown", (val(6) > 0.5 ? 12 : 2) / 48);
    set("BendOsc2Only", val(7));
    set("VibratoRate", clamp((xdLog(val(9), 3, 10, 19) - 2) / 10, 0, 1));
    set("Portamento", val(13));
    set("Unison", val(14));
    set("UnisonDetune", xfLog(xdLog(val(15), 0.001, 0.90, 19), 0.001, 1, 19));
    set("EnvLegatoMode", val(8));
    set("NotePriority", val(12) > 0.5 ? 0 : 0.5);
    let o1 = f32(val(30) * 48), o2 = f32(val(31) * 48);
    if (o1 <= 36 && o2 <= 36 && transpose > 4) { o1 = f32(o1 + 12); o2 = f32(o2 + 12); }     /* (no octave left in Transpose) */
    set("Osc1Pitch", (step ? Math.trunc(o1) : o1) / 48);
    set("Osc2Pitch", (step ? Math.trunc(o2) : o2) / 48);
    for (const [id, k] of [["Osc2Detune", 16], ["Osc1SawWave", 33], ["Osc1PulseWave", 34], ["Osc2SawWave", 35], ["Osc2PulseWave", 36], ["OscSync", 28],
      ["OscPW", 37], ["EnvToPWBothOscs", 74], ["EnvToPitchBothOscs", 75], ["OscBrightness", 38], ["Osc1Mix", 40], ["Osc2Mix", 41],
      ["FilterCutoff", 44], ["FilterResonance", 45], ["FilterMode", 46], ["Filter2PoleBPBlend", 48], ["Filter4PoleMode", 49], ["Filter2PolePush", 79],
      ["FilterKeyFollow", 43], ["FilterEnvAmount", 50], ["FilterEnvInvert", 76], ["AmpEnvDecay", 52], ["AmpEnvSustain", 53], ["AmpEnvRelease", 54],
      ["VelToAmpEnv", 11], ["FilterEnvDecay", 56], ["FilterEnvSustain", 57], ["FilterEnvRelease", 58], ["VelToFilterEnv", 10],
      ["LFO1ModAmount1", 21], ["LFO1ModAmount2", 22], ["PortamentoSlop", 61], ["FilterSlop", 60], ["EnvelopeSlop", 59], ["LevelSlop", 78]]) set(id, val(k));
    for (let k = 0; k < 8; k++) set("PanVoice" + (k + 1), val(62 + k));
    set("OscCrossmod", val(29) * 0.5);
    set("Osc2PWOffset", val(77) * f32(0.75 / 0.95));
    set("EnvToPWAmount", val(73) * f32(0.85 / 1.0555555555));
    set("EnvToPitchAmount", val(39) * f32(36 / 40));
    set("NoiseMix", xdLog(val(42), 0, 1, 35));
    set("AmpEnvAttack", xfLog(f32(xdLog(val(51), 4, 60000, 900) / 3), 4, 60000, 900));
    set("FilterEnvAttack", xfLog(f32(xdLog(val(55), 1, 60000, 900) / 3), 1, 60000, 900));
    set("LFO1TempoSync", sync ? 1 : 0);
    set("LFO1Rate", sync ? SYNC[clamp(Math.trunc(f32(val(17) * 8)), 0, 8)] / 20 : xfLog(xdLog(val(17), 0, 50, 120), 0, 250, 3775));
    [18, 19, 20].forEach((k, i) => set("LFO1Wave" + (i + 1), val(k) >= 0.5 ? 0 : 0.5));
    [["Osc1Pitch", 23], ["Osc2Pitch", 24], ["FilterCutoff", 25], ["Osc1PW", 26], ["Osc2PW", 27]].forEach(([t, k]) => set("LFO1To" + t, val(k) >= 0.5 ? 0.5 : 0));
    const p = patchOf(v, e.a.programName === undefined ? "Init" : e.a.programName, {author: "", license: "", category: "None", project: ""});
    p.xd = 1;
    return p;
  }

  /* one file -> its patches; a bank's in their slots, OB-Xd's unused programs ("Default") as empty ones. null: not a patch file */
  function parseFile(name, bytes) {
    if (!/\.fx[pb]$/i.test(name)) return null;
    let f = null;
    try { f = open(bytes); } catch (e) { /* (not one) */ }
    if (!f) return null;
    if (f.e.tag === "OB-Xf" && !f.bank) return [fromXf(f.e.kids.find(k => k.tag === "program") || f.e)];
    if (f.e.tag !== "discoDSP" && f.e.tag !== "Datsounds") return null;
    if (!f.bank) return [fromXd(f.e)];
    const list = f.e.kids.find(k => k.tag === "programs"), out = [];
    if (!list) return null;
    list.kids.filter(k => k.tag === "program").slice(0, 128).forEach((k, i) => {
      if (((k.a.programName === undefined ? "Default" : k.a.programName).trim().toLowerCase()) !== "default") out[i] = fromXd(k);
    });
    return out.length ? out : null;
  }

  /* ---- the categories: OB-Xf's own. The FM-1 keeps none, so one is known by the patch's name: a file's or the factory's, else
   * guessed from it as the kit does */
  const CATS = ["BASSES", "LEADS", "PLUCKS", "GUITARS", "KEYS", "ORGANS", "MALLETS", "PERCUSSION", "PADS", "STRINGS", "ATMOSPHERES", "SOUNDSCAPES", "VOICES",
                "BELLS", "BRASS", "WINDS", "FX", "DRUMS", "OTHER"];
  const GUESSED = {BASS: "BASSES", LEAD: "LEADS", PAD: "PADS", KEYS: "KEYS", PLUCK: "PLUCKS", BRASS: "BRASS", STRINGS: "STRINGS", FX: "FX", DRUM: "DRUMS"};
  const guess = FK.guessCategory, known = new Map();
  FK.CATS.splice(0, FK.CATS.length, ...CATS);
  FK.guessCategory = name => known.get(name) || GUESSED[guess(name)] || "OTHER";
  function nameOf(p) {
    const c = p.m && p.m.category && p.m.category.toUpperCase();
    if (c && CATS.includes(c) && !known.has(p.name)) known.set(p.name, c);
    return p.name;
  }

  /* ---- the wire (app/ui/ox_library.c) */
  const REC7 = 183, ID = [0x7D, 0x4F, 0x58], WHO = 16, READ = 17, WRITE = 18, EMPTY = 19, PLAY = 20, IS = 80, SLOT = 81, ACK = 95;
  const pack7 = b => { const o = []; for (let i = 0; i < b.length; i += 7) { const g = Array.from(b.slice(i, i + 7)); o.push(g.reduce((t, x, k) => t | (x >> 7) << k, 0), ...g.map(x => x & 127)); } return o; };
  const unpack7 = s => { const o = []; for (let i = 0; i < s.length; i += 8) for (let k = 1; k < 8 && i + k < s.length; k++) o.push(s[i + k] | (s[i] >> (k - 1) & 1) << 7); return new Uint8Array(o); };
  const msg = (cmd, d) => [0xF0, ...ID, cmd, ...d, -(cmd + d.reduce((a, b) => a + b, 0)) & 127, 0xF7];
  function body(d) {                           /* ours, with a good sum: cmd and data; else null */
    if (d.length < 7 || d[0] !== 0xF0 || ID.some((x, i) => d[1 + i] !== x) || d[d.length - 1] !== 0xF7 || d[4] < WHO || d[4] === 64) return null;
    const b = Array.from(d.slice(4, -1));
    return b.reduce((x, y) => x + y, 0) & 127 ? null : b.slice(0, -1);
  }
  const ERR = ["", "it did not understand the message", "refused: not one of your banks", "", "a flash error: the bank is as it was"];
  const wait = ms => new Promise(z => setTimeout(z, ms));
  let chain = Promise.resolve();               /* one at a time */
  /* ... and not while the panel page has the FM-1's wire (its onWire). Opened from disk a page has no locks: then at once */
  async function onWire(fn) {
    const locks = G.navigator && G.navigator.locks;
    if (!locks) return fn();
    let mine = false;
    const t = setTimeout(() => { if (FK.lib) FK.lib.say("The panel page is using the FM-1: waiting for it…"); }, 300);
    try { return await locks.request("obxfm1-wire", () => { mine = true; clearTimeout(t); return fn(); }); }
    catch (e) { if (mine) throw e; return fn(); }
    finally { clearTimeout(t); }
  }
  const serial = (io, fn) => { const go = () => io.pretend ? fn() : onWire(fn), r = chain.then(go, go); chain = r.catch(() => {}); return r; };
  /* sends; take(message) answers undefined (go on) or the result; no message for ms: gives up */
  function talk(io, bytes, take, ms, what) {
    return new Promise((ok, no) => {
      let t = 0, off = null;
      const end = (fn, x) => { clearTimeout(t); off(); fn(x); };
      const arm = () => { clearTimeout(t); t = setTimeout(() => end(no, new Error(what || "no answer")), ms); };
      off = io.listen(d => {
        const r = body(d);
        if (!r) return;
        let x;
        try { x = take(r); } catch (e) { end(no, e); return; }
        if (x !== undefined) end(ok, x); else if (r[0] === SLOT) arm();         /* (a linked panel's messages are not an answer) */
      });
      arm();
      io.send(bytes);
    });
  }
  const acked = (io, cmd, d) => serial(io, async () => {
    for (let n = 0; n < 50; n++) {
      const st = await talk(io, msg(cmd, d), r => r[0] === ACK && r[1] === cmd ? r[4] : undefined, 4000);
      if (!st) return;
      if (st !== 3) throw new Error(ERR[st] || "error " + st);
      await wait(300);                         /* a voice sounds: writing would stop it */
    }
    throw new Error("still sounding: lift the keys and the pedal, then Send again");
  });
  const readRange = (io, bank, from, n, onProgress) => serial(io, () => {
    const out = new Array(n).fill(null), got = new Set();
    return talk(io, msg(READ, [bank, from, n >= 128 ? 0 : n]), r => {
      if (r[0] === ACK && r[1] === READ) throw new Error(ERR[r[4]] || "error " + r[4]);
      if (r[0] !== SLOT || r[1] !== bank || r[2] < from || r[2] >= from + n) return undefined;
      out[r[2] - from] = r.length >= 3 + REC7 ? unpack(unpack7(r.slice(3, 3 + REC7))) : null;
      got.add(r[2]);
      if (onProgress) onProgress(got.size);
      return got.size >= n ? out : undefined;
    }, 4000, "the read stopped");
  });

  /* ---- what the page shows */
  const q = (p, id) => p.q[AT[id]], k01 = (p, id) => q(p, id) / P[AT[id]][2];
  const wave = (p, n) => [q(p, n + "SawWave") && "SAW", q(p, n + "PulseWave") && "PULSE"].filter(Boolean).join(" + ") || "TRI";
  const XP = ["LP4", "LP3", "LP2", "LP1", "HP3", "HP2", "HP1", "BP4", "BP2", "N2", "PH3", "HP2+LP1", "HP3+LP1", "N2+LP1", "PH3+LP1"];
  function filterOf(p) {
    const m = k01(p, "FilterMode"), four = q(p, "Filter4PoleMode");
    if (four && q(p, "Filter4PoleXpander")) { const x = XP[q(p, "FilterXpanderMode")]; return ["4-POLE " + x, /^HP/.test(x) ? "hp" : /^BP/.test(x) ? "bp" : "lp", 4]; }
    if (four) return ["4-POLE", "lp", 4];
    return m < 0.33 ? ["2-POLE LP", "lp", 2] : m > 0.67 ? ["2-POLE HP", "hp", 2] : ["2-POLE " + (q(p, "Filter2PoleBPBlend") ? "BP" : "NOTCH"), "bp", 2];
  }
  FK.oxf = {toQ, toV, kept, pack, unpack, pack7, unpack7, msg, body, xml, writeFxp, fromXf, fromXd, defaults, AT, REC7, WHO, READ, WRITE, EMPTY, PLAY, IS, SLOT, ACK};
                                               /* (the mock and the tests use them) */
  const copy = (p, x) => Object.assign({}, p, x);

  /* ---- the web panel (docs/panel): Edit plays a patch there, Keep in library there brings it back into the slot it came from, an
   * ordinary change here (a slot of the FM-1's: pending until Send). The panel carries `back` for us, so a page loaded again
   * still knows the slot; `me`, this tab's own name, says which of several library pages is meant */
  const ch = typeof BroadcastChannel === "function" ? new BroadcastChannel("obxfm1-editor") : null;
  const token = () => Math.random().toString(36).slice(2);
  let me = token(), giving = null, panel = null;
  try { me = G.sessionStorage.getItem("obxfm1-me") || me; G.sessionStorage.setItem("obxfm1-me", me); } catch (e) { /* (no storage: until it is loaded again) */ }
  /* got: { name, q, home } from the panel; was: the patch it was. What the FM-1 has no room for stays, and OB-Xf's own value of all not turned */
  function kept(was, got) {
    if (!was || !got || !Array.isArray(got.q) || got.q.length !== NP || !got.q.every((x, i) => Number.isInteger(x) && x >= 0 && x <= P[i][2])) return null;
    return copy(was, {name: cleanName(got.name) || "Untitled", q: got.q.slice(), home: homeOf(got), v: was.v ? got.q.map((x, i) => x === was.q[i] ? was.v[i] : toV(i, x)) : null});
  }
  if (ch) ch.onmessage = e => {
    const m = e.data || {};
    if (giving && Date.now() - giving.at > 60000) giving = null;
    if (m.type === "ready" && giving) ch.postMessage(giving.msg);
    else if (giving && m.id === giving.msg.id && (m.type === "got" || m.type === "no")) {
      const {name} = giving.msg.patch;
      giving = null;
      FK.lib.say(m.type === "got" ? name + " is on the panel page: Keep in library there brings it back" : "Edit: " + m.why, m.type === "got" ? "" : "bad");
    } else if (m.type === "keep" && m.from === me) {
      const p = m.back && kept(m.back.p, m.patch), dev = p && m.back.ref && m.back.ref.dev != null;
      const why = p ? FK.lib.putAt(m.back.ref, p, "Kept from the panel: " + p.name + " in " + m.back.where) : "the library page does not know that patch: load both pages again";
      if (why) FK.lib.say("Keep: " + why, "bad");
      ch.postMessage(why ? {type: "refused", id: m.id, why: why + ". SAVE here keeps the sound in a slot"}
                         : {type: "kept", id: m.id, say: "Kept in the library, " + m.back.where + (dev ? ": press Send there to write it to the FM-1" : "")});
    }
  };
  function edit(p, ref, where) {
    if (!ch || (G.location && G.location.protocol === "file:")) { FK.lib.say("Edit needs both pages from one address: run .\\flash.ps1 -Serve and open the library from there", "bad"); return; }
    where = String(where || "").split(" · ")[0];                              /* (the details panel's line: the slot, then what describe() says) */
    giving = {at: Date.now(), msg: {type: "edit", id: token(), from: me, patch: {name: p.name, q: p.q, home: homeOf(p)}, where, back: {ref, p, where}}};
    const mine = giving;
    ch.postMessage(mine.msg);                                                  /* a panel page that is open takes it; else one is opened, and asks */
    if (panel && !panel.closed) panel.focus();
    setTimeout(() => {
      if (giving !== mine) return;
      panel = G.open("panel/", "_blank");
      FK.lib.say(panel ? "Opening the panel page…" : "The browser did not let the panel page open: allow pop-ups here, or open it yourself", panel ? "" : "bad");
    }, 250);
  }
  const unb64 = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
  FK.adapter = {
    id: "obxfm1",
    name: "OB-X FM-1",
    product: /^OB-X FM-1$/,
    deviceName: "FM-1",
    portMatch: /OB-X|FM-1|M-VAVE/i,
    nameLength: R.name,
    bankSize: 128,
    deviceBanks: [1, 2, 3, 4, 5, 6, 7, 8].map(b => ({id: D.factory.length - 1 + b, name: "U" + b, size: 128})),
    fileTypes: [".fxp", ".fxb"],
    colours: ["default"],
    nameOf,
    colourOf: () => "default",
    withName: (p, n) => copy(p, {name: cleanName(n) || "Untitled"}),
    withColour: p => p,
    withFav: (p, f) => copy(p, {fav: !!f}),
    fingerprint: p => p.name + "|" + p.q.join(",") + "|" + homeOf(p).join(",") + (p.fav ? "|fav" : ""),
    soundKey: p => p.q.join(","),
    parseFile,
    fileName: (p, slot) => FK.slotName(slot) + " " + p.name.replace(/[\\/:*?"<>|]/g, "_").trim() + ".fxp",
    serialise: writeFxp,
    describe(p) {
      const m = p.m || {};
      return [p.xd ? "from OB-Xd" : "OB-Xf", m.author && "by " + m.author, m.license, p.fav && "★ favourite"].filter(Boolean).join(" · ");
    },
    actions: [{label: "Edit ▸", title: "Play this patch on the web panel, to change it there; Keep in library there brings it back into this slot", run: edit},
              {label: "★ Favourite", title: "Star or unstar this patch: the FM-1's SEQ lists the starred ones as FAVOURITES",
               run(p, ref) {
                 if (!ref) { FK.lib.say("Open the patch in its bank to star it", "bad"); return; }
                 const why = FK.lib.putAt(ref, FK.adapter.withFav(p, !p.fav), (p.fav ? "Unstarred " : "Starred ") + p.name);
                 if (why) FK.lib.say(why, "bad");
               }}],
    preview(p) {
      const f = filterOf(p), poly = q(p, "Polyphony") + 1, uni = q(p, "Unison") ? q(p, "UnisonVoices") + 1 : 0, rows = (p.vm || []).length;
      const facts = [["OSC 1", wave(p, "Osc1")], ["OSC 2", wave(p, "Osc2")], ["VOICES", poly > 12 ? poly + " (FM-1: 12)" : String(poly)], ["UNISON", uni ? String(uni) : "OFF"],
                     ["LFO SYNC", [q(p, "LFO1TempoSync") && "1", q(p, "LFO2TempoSync") && "2"].filter(Boolean).join(" + ") || "OFF"]];
      if (q(p, "HQMode")) facts.push(["HQ", "ON (FM-1: OFF)"]);
      if (rows) facts.push(["MATRIX", rows + (rows > 1 ? " rows" : " row") + ", not on the FM-1"]);
      return {filter: {label: f[0], kind: f[1], order: f[2], freq: k01(p, "FilterCutoff"), res: k01(p, "FilterResonance")},
              env: {a: k01(p, "AmpEnvAttack"), d: k01(p, "AmpEnvDecay"), s: k01(p, "AmpEnvSustain"), r: k01(p, "AmpEnvRelease")}, facts};
    },
    /* the factory's banks, then what U1 holds on a new FM-1 (tools/patch/starters.tsv): with who made each */
    factory: () => [...D.factory, D.starters].map(b => {
      const all = unb64(b.recs), slots = new Array(128).fill(null);
      b.m.forEach(([category, author, license], s) => {
        const r = new Uint8Array(R.size);
        r.set(all.subarray(s * R.used, (s + 1) * R.used));
        slots[s] = copy(unpack(r), {m: {category, author, license, project: ""}});
        if (b === D.starters && !author.startsWith("Kris Bishop")) slots[s].xd = 1;
      });
      return {name: b.name, slots};
    }),
    device: {
      async identify(io) {
        const r = await serial(io, () => talk(io, msg(WHO, []), r => r[0] === IS ? r : undefined, 1500));
        const [product, version] = String.fromCharCode(...r.slice(1)).split("\0");
        return {product, version: /^\d+$/.test(version) ? "build " + (+version).toString(16).padStart(8, "0") : version};
      },
      read: (io, bank, size, onProgress) => readRange(io, bank, 0, size, onProgress),
      readSlot: async (io, bank, slot) => (await readRange(io, bank, slot, 1))[0],
      write: (io, bank, slot, p) => acked(io, WRITE, [bank, slot, ...pack7(pack(p))]),
      clear: (io, bank, slot) => acked(io, EMPTY, [bank, slot]),
      audition: (io, p) => acked(io, PLAY, pack7(pack(p))),
    },
    mock: () => FK.mockDevice(),
  };
})(typeof window !== "undefined" ? window : globalThis);
