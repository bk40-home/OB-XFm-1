// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// Linked to an FM-1: the page's follow.js between two of the firmware's simulators, one as the page's and one as the FM-1:
//   node tests/follow_test.mjs HOST
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { createRequire } from "node:module";
import { Link, ID, CMD, N, parse } from "../docs/panel/link.js";
import { Follow } from "../docs/panel/follow.js";

const { firmware } = createRequire(import.meta.url)("./firmware.js");
const P = JSON.parse(fs.readFileSync(new URL("../docs/panel/layout.json", import.meta.url), "utf8")).params;
const at = Object.fromEntries(P.map((p, i) => [p.key, i])), live = P.map((_, i) => i).filter((i) => i !== at.HQMode);
const rnd = (n) => Math.floor(Math.random() * (n + 1)), sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const host = path.resolve(process.argv[2]), web = firmware(host, "follow-page"), dev = firmware(host, "follow-fm1");
let follow = null, lose = 0, sentSim = 0, sentFm = 0, lost = 0;
const counted = (b) => b[4] !== CMD.ON;                                  // (all but the renewals)
const sim = new Link(P, { send: (b) => { sentSim += counted(b); web.send(b); }, onWhole: () => follow?.simWhole(), onOne: (i, v) => follow?.simOne(i, v) });
const fm = new Link(P, { send: (b) => { sentFm += counted(b); if (Math.random() >= lose) dev.send(b); }, onWhole: () => follow?.fmWhole(), onOne: (i, v) => follow?.fmOne(i, v) });
web.listen((b) => sim.heard(b));
dev.listen((b) => { if (Math.random() >= lose) fm.heard(b); });
const timer = setInterval(() => { sim.tick(); fm.tick(); follow?.tick(); }, 8);

const both = () => [sim, fm].map((l) => JSON.stringify([l.state?.bank, l.state?.slot, l.sound, l.values?.[ID.TEMPO], l.values?.[ID.UNI]]));
async function alike(what) {                // the two the same, and no more said about it
  for (let t = 0; t < 8000; t += 50) {
    await sleep(50);
    const [a, b] = both();
    if (a !== b || !follow.same || sim.waiting.size || fm.waiting.size) continue;
    await sleep(500);                       // (a whole sooner than CROSS_MS after a value sends that again, once)
    const n = sentSim + sentFm;
    sim.ask(); fm.ask();                    // (what they really have, not only what the links think)
    await sleep(400);
    const [c, d] = both();
    if (c === d && follow.same) { assert.equal(sentSim + sentFm, n, what + ": the two go on talking"); return; }
  }
  const [a, b] = both();
  assert.fail(`${what}: not the same\npage ${a}\nFM-1 ${b}`);
}
const link = (keep) => { follow = new Follow(sim, fm, { keep, onLost: () => lost++ }); fm.start(); };
const unlink = () => { fm.stop(); follow = null; };
async function until(f, what) { for (let t = 0; t < 5000; t += 20) { if (f()) return; await sleep(20); } assert.fail(what); }

// 1. linked: the FM-1's program, tempo and UNI MAX come, though the page was elsewhere; the FM-1 is asked for nothing else
dev.run("turn PRESET 9"); sim.start(); await until(() => sim.state, "no simulator");
sim.go(2, 7); sim.set(ID.TEMPO, 77); await until(() => sim.state.slot === 7, "it did not go");
sentFm = 0; link(null); await alike("linked");
assert.deepEqual([fm.state.bank, fm.state.slot, fm.state.tempo], [0, 9, 120]);
assert.equal(sentFm, 0, "the FM-1 was changed by linking");

// 2. a hand on the FM-1, on the simulator, on the page: each reaches the other
dev.run("tap HOME"); dev.run("turn K1 5"); await alike("a knob on the FM-1");
const cut = fm.values[at.FilterCutoff];
web.run("tap HOME"); web.run("turn K1 -9"); await sleep(300); await alike("a knob on the simulator");
assert.ok(fm.values[at.FilterCutoff] < cut, "the simulator's knob did not reach the FM-1");
for (let i = 0; i < 60; i++) { follow.set(live[rnd(live.length - 1)], rnd(48)); await sleep(8); }
follow.set(ID.TEMPO, 133); follow.set(ID.HOME, at.Tune); await alike("the page");
await dev.expect("bpm", 133); await web.expect("bpm", 133);
follow.set(ID.STAR, 1); await sleep(300); await dev.expect("favs", 1); await web.expect("favs", 0);

// 3. programs: from the FM-1, from the simulator, fast, and by the page's buttons
for (let i = 0; i < 6; i++) { dev.run("turn PRESET 1"); await sleep(rnd(60)); }
await alike("PRESET on the FM-1"); assert.equal(fm.state.slot, 15);
for (let i = 0; i < 6; i++) { web.run("turn PRESET 1"); await sleep(rnd(60)); }
await alike("PRESET on the simulator"); assert.equal(fm.state.slot, 21);
fm.step(-1); await alike("PREV"); assert.equal(sim.state.slot, 20);

// 4. a bank of the FM-1's own: the simulator has nothing in that slot, and shows the FM-1's patch all the same
await fm.save(6, 3, { ...fm.sound, name: "Only there" }); await alike("saved on the FM-1");
assert.deepEqual([sim.state.bank, sim.state.slot, sim.state.name, sim.state.edited], [6, 3, "Only there", true]);
assert.equal(fm.state.edited, false);
follow.set(at.FilterCutoff, 77); fm.go(6, 3); await alike("UNDO"); assert.notEqual(sim.values[at.FilterCutoff], 77);

// 5. unlinked: each on its own. Linked again with the page's sound kept: the FM-1 plays it, in the place it was at
unlink(); await sleep(200);
sim.go(1, 1); await until(() => sim.state.slot === 1, "it did not go"); sim.set(at.FilterCutoff, 3210); await sleep(300);
const mine = sim.sound;
assert.equal(fm.state, null);
link(mine); await alike("the page's kept");
assert.deepEqual([fm.sound, fm.state.bank, fm.state.slot, fm.state.edited], [mine, 6, 3, true]);

// 6. a quarter of the FM-1's messages lost while all three are used; then one renewal
lose = 0.25;
for (let i = 0; i < 80; i++) {
  if (i % 4 === 0) dev.run(`turn K${1 + rnd(3)} ${rnd(1) ? 4 : -4}`);
  if (i % 4 === 1) web.run(`turn K${1 + rnd(3)} ${rnd(1) ? 4 : -4}`);
  if (i % 4 === 2) follow.set(live[rnd(live.length - 1)], rnd(1));
  if (i % 20 === 19) (i % 40 === 39 ? dev : web).run("turn PRESET 1");
  await sleep(20);
}
lose = 0; fm.ask(); await alike("after losses");

// ... the message with a step on the simulator lost: back to where the FM-1 is
await sleep(300);
const at0 = fm.state.slot;
lose = 1; web.run("turn PRESET 1"); await until(() => follow.moving !== null, "the step was not passed on"); lose = 0;
await alike("a lost step"); assert.equal(fm.state.slot, at0);

// 7. the page's sound to an FM-1 that does not take it: said, and the FM-1's own is there
unlink(); await sleep(200);
sim.set(at.FilterCutoff, 5); await sleep(200);
const send = fm.send; fm.send = (b) => { if (b[4] !== CMD.PLAY) send(b); };
link(sim.sound); await alike("the page's not taken"); assert.equal(lost, 1); assert.notEqual(fm.values[at.FilterCutoff], 5);
clearInterval(timer); web.close(); dev.close();
console.log("follow_test: the simulator with the FM-1: knobs, programs, banks, both ways, lost messages, the page's sound kept: ok");
