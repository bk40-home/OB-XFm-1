// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The simulator as the web panel has it (docs/panel/sim), in fm1-base's stand-in for a worklet, no browser:  node tests/sim_test.mjs
import assert from "node:assert/strict";
import fs from "node:fs";
import { startEmu } from "../base/tests/emu_harness.mjs";
import { Link } from "../docs/panel/link.js";

const DIR = new URL("../docs/panel/", import.meta.url), P = JSON.parse(fs.readFileSync(new URL("layout.json", DIR), "utf8")).params;
const at = Object.fromEntries(P.map((p, i) => [p.key, i]));
const emu = await startEmu(new URL("sim", DIR).pathname);
const link = new Link(P, { now: () => currentTime * 1000, send: (data) => emu.send({ type: "app", part: "midi", data }) });
function run(ms) {
  let peak = 0;
  for (let t = 0; t < ms; t += 20) {
    peak = Math.max(peak, emu.run(20));
    for (const m of emu.take("midi")) for (const b of m.msgs) if (b[0] === 0xf0) link.heard(b);
    link.tick();
  }
  return peak;
}
const text = (id, q, sync = 0) => { const a = emu.ex.web_ox_text(id, q, sync), m = new Uint8Array(emu.ex.memory.buffer, a, 16); return String.fromCharCode(...m.subarray(0, m.indexOf(0))); };

// the words: the layout's own (made by the same C code), and values that have none there
P.forEach((p, id) => p.words?.forEach((w, q) => assert.equal(text(id, q), w, p.key)));
assert.match(text(at.FilterCutoff, 4000), /KHZ$/);
assert.equal(text(at.LFO1Rate, 4000), "250 HZ");
assert.equal(text(at.LFO1Rate, 4000, 1), "1/32 T");
assert.equal(text(200, 0), "");

// the link, and that what it sets is heard: a note, then its level taken away
run(1300);
link.start();
run(100);
assert.ok(link.state, "no answer");
link.play({ name: "Init", q: P.map((p) => p.init) });
run(200);
assert.equal(link.state.name, "Init");
emu.send({ type: "keys", mask: 1 << 7 });
const loud = run(400);
assert.ok(loud > 0.01, "silent: " + loud);
assert.ok(emu.take("app").some((m) => m.voices), "no voice reported");
for (const k of ["Osc1Mix", "Osc2Mix", "RingModMix", "NoiseMix"]) link.set(at[k], 0);
run(300);
const quiet = run(200);
assert.ok(quiet < loud / 100, `the mixer closed, and still ${quiet} of ${loud}`);
// ... a knob on the FM-1: HOME's first is the cutoff
const was = link.values[at.FilterCutoff];
emu.send({ type: "keys", mask: 0 });
emu.send({ type: "enc", role: 3, n: was ? -1 : 1 });
run(100);
assert.notEqual(link.values[at.FilterCutoff], was);
// ... GLOBAL 3's USB stays the computer's: a browser has no port, and as a host the simulator would not hear the page
for (let i = 0; i < 80 && emu.ex.web_ox_view() !== 34; i++) { emu.send({ type: "enc", role: 1, n: 1 }); run(60); }       // (ALGO, to the page)
assert.equal(emu.ex.web_ox_view(), 34, "GLOBAL 3 not reached");
emu.send({ type: "enc", role: 3, n: 1 });
run(400);
assert.equal(emu.ex.web_ox_host(), 0, "a USB host in the browser");
console.log(`sim_test: words, sound, voices, the link both ways, no USB host in ${emu.ex.memory.buffer.byteLength >> 20} MB: ok`);
