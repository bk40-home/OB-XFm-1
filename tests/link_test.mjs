// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The live link, the page's own link.js against the firmware in its simulator:  node tests/link_test.mjs HOST
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { createRequire } from "node:module";
import { Link, ID, N, CMD, NONE, RENEW_MS, frame, parse, pack, unpack, bankName } from "../docs/panel/link.js";

const { firmware } = createRequire(import.meta.url)("./firmware.js");
const P = JSON.parse(fs.readFileSync(new URL("../docs/panel/layout.json", import.meta.url), "utf8")).params;
const at = Object.fromEntries(P.map((p, i) => [p.key, i])), HQ = at.HQMode, live = P.map((_, i) => i).filter((i) => i !== HQ);
const rnd = (n) => Math.floor(Math.random() * (n + 1)), other = (id, was) => { let v; do v = rnd(P[id].steps); while (v === was); return v; };

// the record in 7 bits, there and back
for (let t = 0; t < 200; t++) {
  const p = { name: "n".repeat(rnd(32)), q: P.map((x) => rnd(x.steps)), home: [rnd(103), NONE, 0, 1] };
  assert.deepEqual(unpack(P, pack(P, p)), p);
}
assert.deepEqual([0, 4, 5, 12].map(bankName), ["F1", "F5", "U1", "U8"]);

const GLOBAL1 = 32;                                        // (ox_state.c V_GLOBAL1)
const fw = firmware(path.resolve(process.argv[2]), "link");
let clock = 0, lose = 0, sent = [], got = [], ones = [], wholes = 0, refused = [];
const link = new Link(P, {
  now: () => clock,
  send: (b) => { sent.push(b); if (Math.random() >= lose) fw.send(b); },
  onWhole: () => wholes++, onOne: (id, v) => ones.push([id, v]), onRefused: (...a) => refused.push(a),
});
fw.listen((b) => { got.push(b); if (Math.random() >= lose) link.heard(b); });
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
// all that was sent is taken and answered: the simulator says so itself (its script is read in order)
async function settle(ms = 60) { fw.run(`wait ${ms}`); fw.run("sysex_out"); await fw.expect("test", 0); await sleep(5); }
const flush = async () => { clock += 40; link.tick(); await settle(); };
const reset = () => { sent = []; got = []; ones = []; refused = []; wholes = 0; };
// what the firmware has, asked for afresh by another page's eyes
async function truth() {
  let s = null;
  clock += 500;                                                  // (what was sent before is no longer on its way)
  const off = fw.listen((b) => { const m = parse(b); if (m?.cmd === CMD.IS) s = { bank: m.data[0], slot: m.data[1], flags: m.data[3], ...unpack(P, m.data.slice(7)) }; });
  fw.send(frame(CMD.ON, [1]));
  await settle();
  off();
  assert.ok(s, "no answer to 21");
  return s;
}

// 1. not linked: nothing is sent unasked. Linked: the whole sound, then nothing while nothing changes
fw.run("turn PRESET 1"); await settle(200);
assert.equal(got.length, 0, "not linked, and it spoke");
link.set(at.Osc1Mix, 123);                                  // (set before the first answer: put on top of what is there)
const early = [...link.waiting];
link.start(); await settle();
assert.equal(wholes, 1);
for (const [id, v] of early) assert.equal(link.state.q[id], v);
assert.equal(link.state.bank, 0); assert.equal(link.state.slot, 1); assert.equal(link.state.tempo, 120);
await flush();
assert.deepEqual((await truth()).q, link.values.slice(0, N));
reset(); await settle(3000);
assert.equal(got.length, 0, "linked and still, and it spoke");

// 2. every parameter set from the page: taken, and not said back
link.go(0, 0); await settle(); reset();
const want = link.values.slice(0, N);
for (const id of live) { want[id] = other(id, want[id]); link.set(id, want[id]); if (id % 5 === 0) await flush(); }
await flush();
assert.deepEqual(got.map((b) => [...parse(b).data]), [[ID.EDITED, 0, 1]], "an echo");
assert.equal(link.state.edited, true);
assert.deepEqual((await truth()).q, want);
// ... a sweep: one message each 33 ms at most, and the last value arrives
reset();
for (let v = 0; v <= 4000; v += 10) { clock += 2; link.set(at.FilterCutoff, v); }
await flush();
assert.ok(sent.length <= 400 * 2 / 33 + 2, sent.length + " messages for a sweep of 0.8 s");
await fw.expect("cutoff", 4000);
assert.equal(got.length, 0);

// 3. every parameter turned on the FM-1: said once a pass, and the page has what the FM-1 has
link.play({ name: "Init", q: P.map((p) => p.init) }); await settle(); await settle(); reset();
assert.equal(link.state.name, "Init");
const seen = new Set();
for (let view = 1; view <= 36; view++) {                         // the pages, by ALGORITHM (from HOME); 6 are the effects'
  if (view === 1) await fw.expect("view", 0);
  fw.run("turn ALGO 1");
  link.ask();                                                    // (the simulator's 30 s go by faster than this page's)
  for (const k of [1, 2, 3, 4]) for (const by of [1, -1]) { ones = []; fw.run(`turn K${k} ${by}`); await settle(); for (const [id] of ones) if (id < N) seen.add(id); }
}
assert.deepEqual(live.filter((i) => !seen.has(i)).map((i) => P[i].key), [], "turned on the FM-1, not heard");
assert.deepEqual((await truth()).q, link.values.slice(0, N));

// 4. what is not a parameter: HOME's knobs, tempo, UNI MAX, the star (a factory patch's: a setting)
link.go(1, 3); await settle(); reset();
link.set(ID.HOME + 2, at.LFO1Rate); link.set(ID.TEMPO, 97); link.set(ID.UNI, 3); link.set(ID.STAR, 1);
await flush();
await fw.expect("bpm", 97); await fw.expect("unimax", 4); await fw.expect("favs", 1);
let s = await truth();
assert.deepEqual([s.home[2], s.flags], [at.LFO1Rate, 3]);
assert.equal(got.filter((b) => parse(b).cmd === CMD.ONE).length, 1);          // (edited)
// ... refused, and the real value comes back by itself
reset();
link.set(HQ, 1); link.set(ID.TEMPO, 5000); link.set(ID.UNI, 9); link.set(at.FilterCutoff, 4001); link.set(ID.HOME, HQ);
await flush();
assert.equal(refused.length, 5);
assert.deepEqual([link.values[HQ], link.values[ID.TEMPO], link.values[ID.UNI], link.values[at.FilterCutoff], link.values[ID.HOME]],
                 [s.q[HQ], 97, 3, s.q[at.FilterCutoff], s.home[0]]);

// 5. places: steps pass over empty slots, going to an empty one is Init, one there is not is refused; the same slot again undoes
link.go(4, 127); await settle();
assert.equal(link.state.slots, 128); assert.equal(link.state.slot, 127);
link.step(1); await settle();
assert.deepEqual([link.state.bank, link.state.slot], [5, 0], "past F5: U1's starters");
link.go(5, 67); await settle(); link.step(1); await settle();
assert.deepEqual([link.state.bank, link.state.slot], [0, 0], "past them: the user banks are empty");
link.go(5, 0); await settle(); link.step(-1); await settle();
assert.deepEqual([link.state.bank, link.state.slot], [4, 127]);
const slot = link.state.q.slice();
link.set(at.FilterCutoff, other(at.FilterCutoff, slot[at.FilterCutoff])); await flush();
reset(); link.go(4, 127); await settle();
assert.equal(wholes, 1); assert.deepEqual(link.state.q, slot); assert.equal(link.state.edited, false);
link.go(5, 99); await settle();
assert.deepEqual([link.state.bank, link.state.slot, link.state.name], [5, 99, "Init"]);
reset(); link.go(13, 0); await settle();
assert.deepEqual(refused.map((r) => r[0]), [CMD.GO]);
// ... the FM-1's own PRESET, and its SAVE into another place (it has another place, the same sound)
link.go(0, 5); await settle(); reset();
fw.run("turn PRESET 1"); await settle();
assert.equal(wholes, 1); assert.equal(link.state.slot, 6);
// ... the patch list on its screen, from any view
await fw.expect("source", 0); await fw.expect("listed", 688);
reset(); link.list(); await settle(); await fw.expect("view", 35); assert.equal(refused.length, 0);
fw.run("tap HOME"); await settle(); await fw.expect("view", 0);
reset(); fw.run("tap SAVE"); fw.run("wait 100"); fw.run("tap SAVE"); await settle(300);
assert.ok(wholes >= 1); assert.deepEqual([link.state.bank, link.state.slot], [5, 68]);
// ... a user patch's star is in flash: not while something sounds
fw.run("key 5 down 90"); await settle(200); reset();
link.set(ID.STAR, 1); await flush();
assert.match(refused[0][2], /busy/); assert.equal(link.state.star, false);
fw.run("key 5 up"); for (const x of ["press OCT-", "press OCT+", "release OCT-", "release OCT+"]) fw.run(x);
await settle(3000); reset();
link.set(ID.STAR, 1); await flush();
assert.equal(refused.length, 0); assert.equal((await truth()).flags, 2);

// 6. nonsense: a wrong sum, a wrong length
reset();
const bad = frame(CMD.SET, [1, 0, 1]); bad[bad.length - 2] ^= 1;
fw.send(bad); fw.send(frame(CMD.SET, [1, 0])); fw.send(frame(CMD.ON, [2])); await settle();
assert.deepEqual(got.map((b) => parse(b).data[3]), [1, 1, 1]);

// 7. a third of the messages lost, both ways, both sides turning; then one renewal, and they are the same
lose = 0.33;
for (let t = 0; t < 60; t++) {
  const id = live[rnd(live.length - 1)];
  if (t % 3) link.set(id, rnd(P[id].steps)); else fw.run(`turn K${1 + rnd(3)} ${rnd(1) ? 7 : -7}`);
  if (t % 20 === 19) link.step(1);
  await flush();
}
lose = 0;
clock += RENEW_MS; link.tick(); await settle(); await settle();
s = await truth();
assert.deepEqual([link.state.bank, link.state.slot, link.state.name, link.values.slice(0, N)], [s.bank, s.slot, s.name, s.q]);

// ... a whole that was on its way while a value went out: the value stays, and goes out again
link.go(0, 3); await settle(); link.ask(); await settle();
const before = frame(CMD.IS, [...got.map((b) => parse(b)).filter((m) => m?.cmd === CMD.IS).at(-1).data]);
link.set(at.FilterCutoff, 1717); await flush();
link.heard(before);
assert.equal(link.values[at.FilterCutoff], 1717, "an old whole took the new value back");
await flush(); assert.equal((await truth()).q[at.FilterCutoff], 1717);

// 8. the MIDI channel it listens to: said with the whole, also when it changes on the FM-1
assert.equal(link.state.channel, 0);
fw.run("tap HOME"); await settle();
for (let v = 0; v < 50 && (await fw.look("view")) !== GLOBAL1; v++) { fw.run("turn ALGO 1"); await settle(20); }
reset(); link.ask(); await settle(); fw.run("turn K3 5"); await settle();
assert.equal(link.state.channel, 5); assert.ok(wholes >= 2);
fw.run("turn K3 -5"); await settle();
assert.equal(link.state.channel, 0);

// 9. save: written, read back, gone to; the names of a bank; what plays is not asked twice; busy while a key sounds
const tick = setInterval(() => { clock += 5; link.tick(); }, 5);
link.play({ name: "Init", q: P.map((p) => p.init) }); await settle();
link.set(at.FilterCutoff, 1234); link.set(ID.HOME + 1, at.Tune); await settle();
await link.save(7, 41, { ...link.sound, name: "From the page" }); await settle();
s = await truth();
assert.deepEqual([s.bank, s.slot, s.name, s.flags, s.q[at.FilterCutoff], s.home[1]], [7, 41, "From the page", 0, 1234, at.Tune]);
await link.save(7, 41, { ...link.sound, star: true }); await settle();
assert.equal((await truth()).flags, 2, "its star is lost");
const names = await link.names(7);
assert.equal(names.length, 128); assert.deepEqual([names[41], names[40], names.filter(Boolean).length], ["From the page", null, 1]);
await assert.rejects(link.save(0, 3, link.sound), /refused/);
let busy = 0;
fw.run("key 5 down 90"); await settle(200);
const late = link.save(7, 42, link.sound, { onBusy: () => { if (++busy === 2) { fw.run("key 5 up"); for (const x of ["press OCT-", "press OCT+", "release OCT-", "release OCT+"]) fw.run(x); } } });
await late; await settle();
assert.ok(busy >= 2); assert.equal((await truth()).slot, 42);
fw.run("key 5 down 90"); await settle(200);
await assert.rejects(link.save(7, 43, link.sound, { cancelled: () => true }), /not saved/);
fw.run("key 5 up"); fw.run("wait 3000"); await settle();
lose = 1; await assert.rejects(link.save(7, 43, link.sound), /no answer/); lose = 0;
assert.equal(link.waits.size, 0);
clearInterval(tick);
link.ask(); await settle();

// 10. the page closed: 30 s later the FM-1 says no more; the page back: it does. Said off: at once
fw.run("wait 31000"); await settle(); reset();
fw.run("turn PRESET 1"); await settle();
assert.equal(got.length, 0, "it still speaks");
clock += RENEW_MS; link.tick(); await settle();
assert.equal(wholes, 1);
link.stop(); await settle(); reset();
fw.run("turn PRESET 1"); await settle();
assert.equal(got.length, 0);
fw.close();
console.log(`link_test: ${live.length} parameters both ways, no echo; places, tempo, UNI MAX, star; refused, lost and late messages; channel; save: ok`);
