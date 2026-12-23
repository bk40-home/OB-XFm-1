// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The two web pages together, no browser: the library's adapter and the panel's library.js over a real BroadcastChannel and real locks,
// the panel's link and the library's transfers on one FM-1, the firmware in its simulator:
//   node tests/handoff_test.mjs DATA.json KIT HOST
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { createRequire } from "node:module";
import { Link, ID } from "../docs/panel/link.js";
import { onWire, createLibrary } from "../docs/panel/library.js";

const need = createRequire(import.meta.url), { firmware } = need("./firmware.js");
const [data, kit, host] = process.argv.slice(2), ROOT = path.resolve(path.dirname(new URL(import.meta.url).pathname), "..");
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function until(f, what) { for (let t = 0; t < 8000; t += 10) { if (f()) return; await sleep(10); } assert.fail(what); }
if (!navigator.locks) {                    // (Node before 24 has none: the part of the Web Locks API that the pages use)
  const queues = new Map();
  navigator.locks = { request(name, opts, fn = opts) {
    const before = queues.get(name) ?? Promise.resolve(), signal = opts.signal;
    let off = false;
    const run = before.then(() => { if (!off) return fn({ name }); });
    queues.set(name, run.catch(() => {}));
    return signal ? Promise.race([run, new Promise((_, no) => signal.addEventListener("abort", () => { off = true; no(signal.reason); }))]) : run;
  } };
}

// ---- the library page: its adapter, and as much of the page (fm1-kit's core.js) as that asks for
globalThis.FK_DATA = JSON.parse(fs.readFileSync(data, "utf8"));
globalThis.window = undefined;
for (const f of ["model.js", "zip.js"]) need(path.resolve(kit, "library", f));
for (const f of ["adapter-obxfm1.js", "mock-obxfm1.js"]) need(path.join(ROOT, "library", f));
const FK = globalThis.FK, A = FK.adapter, slots = new Map(), said = [];
let refuse = "", opened = 0;
FK.lib = { say: (t) => said.push(t), putAt: (ref, p) => { if (refuse) return refuse; slots.set(JSON.stringify(ref), p); return ""; } };
globalThis.open = () => { opened++; return { closed: false, focus() {} }; };
const edit = A.actions.find((a) => /^Edit/.test(a.label)).run, at = (id) => FK.oxf.AT[id], ref = { dev: 7, s: 4 };

// ---- the panel page: its link and its library.js
const P = JSON.parse(fs.readFileSync(new URL("../docs/panel/layout.json", import.meta.url), "utf8")).params;
const fw = firmware(path.resolve(host), "handoff");
let lib = null, no = "", lost = 0;
const link = new Link(P, { send: (b) => fw.send(b), alone: onWire, onWhole: (s) => lib?.whole(link, s), onOne: () => lib?.now(link) });
fw.listen((b) => link.heard(b));
const timer = setInterval(() => link.tick(), 8);
const panelPage = () => createLibrary({ onEdit: () => no, onTaken() { if (link.state) lib.whole(link, link.state); }, onLost: () => lost++ });
const turn = (id, v) => { link.set(at(id), v); lib.now(link); };
const all = A.factory().flatMap((b) => b.slots).filter(Boolean), [one] = A.parseFile("x.fxp", A.serialise(all[30]));
Object.assign(one, { m: { author: "Å", license: "CC0", category: "Pads", project: "x" }, vm: [[0, "Strike", "FilterCutoff", 0.5]], fav: true });

// 1. Edit with no panel page: one is opened, asks, and has it as soon as its sound is on
edit(one, ref, "U3 005 · OB-Xf · by Å");
await sleep(400);
assert.equal(opened, 1);
lib = panelPage();
await until(() => said.some((s) => /is on the panel page/.test(s)), "the panel page did not take it");
assert.equal(lib.here, null);
link.start();
await until(() => lib.here, "it did not play");
assert.deepEqual([link.sound.q, lib.here], [one.q, { name: one.name, where: "U3 005" }]);

// 2. Keep: what was turned, and all that the FM-1 has no room for
const cut = one.q[at("FilterCutoff")] > 2000 ? 1000 : 3000;
turn("FilterCutoff", cut); link.set(ID.HOME + 1, at("Tune"));
assert.match(await lib.keep(link), /U3 005: press Send/);
let p = slots.get(JSON.stringify(ref));
assert.deepEqual([p.name, p.q[at("FilterCutoff")], p.home[1], p.m, p.vm, p.fav], [one.name, cut, at("Tune"), one.m, one.vm, true]);
one.v.forEach((v, i) => assert.equal(p.v[i], i === at("FilterCutoff") ? FK.oxf.toV(i, cut) : v, P[i].key));
const [back] = A.parseFile("x.fxp", A.serialise(p));
assert.equal(A.fingerprint(back), A.fingerprint(p));
// ... UNDO: as the library has it now
turn("FilterCutoff", 7); await sleep(100); lib.undo(link);
await until(() => link.sound.q[at("FilterCutoff")] === cut, "no undo");
assert.ok(lib.here);

// 3. no longer the library's: another patch loaded, not a SAVE of it, nor a renewal, nor a knob
turn("FilterResonance", 1234); await sleep(100); link.ask(); await sleep(300);
assert.ok(lib.here, "a renewal dropped it");
await link.save(6, 9, { ...link.sound, name: "Saved" }); await until(() => link.state.name === "Saved", "not gone to"); await sleep(100);
assert.ok(lib.here, "a SAVE dropped it");
link.step(1); await until(() => !lib.here, "another patch, and Keep would still put it into the slot");
await assert.rejects(lib.keep(link), /nothing from the library/);
// ... nor another FM-1's sound, edited or not
edit(p, ref, "U3 005"); await until(() => lib.here, "a second Edit");
assert.equal(opened, 1, "a second panel page");
lib.doubt(); lib.whole({ sound: { ...link.sound, q: all[3].q } }, { edited: true });
assert.equal(lib.here, null);

// 4. refusals: the library's reason on the panel, the panel's in the library; no library page
edit(p, { src: "f1", s: 0 }, "F1 001"); await until(() => lib.here, "a third Edit");
refuse = "F1 is built in"; await assert.rejects(lib.keep(link), /F1 is built in.*SAVE/); refuse = "";
no = "a question is open"; said.length = 0; edit(all[5], ref, "U3 005");
await until(() => said.some((s) => /a question is open/.test(s)), "its no was not said");
no = ""; assert.equal(lib.here.where, "F1 001");
const other = new BroadcastChannel("obxfm1-editor");
other.postMessage({ type: "edit", id: "x", from: "another library page", patch: { name: all[8].name, q: all[8].q, home: [255, 255, 255, 255] }, where: "" });
await until(() => lib.here && lib.here.name === all[8].name, "another page's Edit");
slots.clear(); await assert.rejects(lib.keep(link), /does not answer/); assert.equal(slots.size, 0, "kept by the wrong page");
other.postMessage({ type: "edit", id: "y", patch: { name: "x", q: [1, 2] } }); await sleep(50);
assert.equal(lib.here.name, all[8].name);

// 5. the wire: a bank's transfer in the library while the panel saves and reads names, over and over; each gets its own answers
let writes = 0, busy = false;
const U = A.deviceBanks[1].id;
const send = (async () => { for (let s = 0; s < 60; s++) { await A.device.write(fw, U, s, all[s]); writes++; } busy = true;
  for (let s = 0; s < 60; s++) assert.equal(A.fingerprint(await A.device.readSlot(fw, U, s)), A.fingerprint(all[s])); })();
const panel = (async () => { for (let k = 0; k < 6; k++) { await link.save(U, 100 + k, { ...link.sound, name: "Panel " + k }); assert.equal((await link.names(U))[100 + k], "Panel " + k); } })();
await Promise.all([send, panel]);
const u2 = await A.device.read(fw, U, 128);
assert.equal(writes, 60); assert.ok(busy); assert.equal(u2.filter(Boolean).length, 66); assert.equal(u2[105].name, "Panel 5");
// ... one waits while the other has it, says so, and can give up; the Sandbox never waits
let free, waited = 0;
const held = navigator.locks.request("obxfm1-wire", () => new Promise((r) => { free = r; }));
await sleep(20); said.length = 0;
await A.device.write(A.mock(), U, 0, all[1]);
let done = false;
const w = A.device.write(fw, U, 0, all[1]).then(() => { done = true; });
await assert.rejects(link.save(U, 1, link.sound, { onWait: () => waited++, cancelled: () => waited > 0 }), /not saved/);
assert.equal(waited, 1); assert.equal(done, false); assert.ok(said.some((s) => /panel page is using/.test(s)));
free(); await held; await w;
// ... the link closed before its turn: an error, and the wire is free again
const late = navigator.locks.request("obxfm1-wire", () => sleep(100)), gone = link.save(U, 1, link.sound);
await sleep(20); link.stop(); await assert.rejects(gone, /closed/); await late;
await A.device.write(fw, U, 0, all[2]);
assert.equal(lost, 0);

clearInterval(timer); lib.close(); other.close(); fw.close();
console.log("handoff_test: Edit, Keep, UNDO, another patch, refusals; the two pages' transfers on one wire: ok");
process.exit(0);
