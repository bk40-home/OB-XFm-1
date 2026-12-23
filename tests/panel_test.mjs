// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The panel's layout and its rules, no browser: node tests/panel_test.mjs
import assert from "node:assert/strict";
import fs from "node:fs";
import { labelFrames, filterShown, listChoices } from "../docs/panel/panel.js";

const D = new URL("../docs/panel/", import.meta.url), L = JSON.parse(fs.readFileSync(new URL("layout.json", D), "utf8"));
const W = L.widgets, P = L.params, by = Object.fromEntries(W.map((w) => [w.n, w]));

assert.equal(P.length, 104);
P.forEach((p, i) => assert.equal(W.filter((w) => w.id === i).length, 1, p.key + ": not one control"));
assert.deepEqual(W.filter((w) => w.id !== undefined && w.dim).map((w) => P[w.id].key), ["HQMode"], "103 of them live");
for (const p of P) {
  assert.ok(p.label && p.name && p.init >= 0 && p.init <= p.steps, p.key);
  if (p.words) assert.equal(p.words.length, p.steps + 1, p.key + "'s words");
}
for (const w of W) {
  assert.ok(w.x >= 0 && w.y >= 0 && w.x + w.w <= L.w && w.y + w.h <= L.h, w.n + " is off the panel");
  for (const f of !w.pic ? [] : w.k === "knob" || w.k === "slider" ? [w.pic + "-layer1", w.pic + "-layer2"] : [w.pic])
    assert.ok(fs.existsSync(new URL(`art/${f}.svg`, D)), f + ".svg is missing");
  if (w.id === undefined) continue;
  const n = P[w.id].steps + 1;                                  // a picture for every value
  if (w.k === "toggle") assert.ok(n === 2 && w.frames === 4, w.n);
  if (w.k === "multi") assert.ok(n === 3 && w.frames === 6, w.n);
  if (w.k === "list") {
    const c = listChoices(P[w.id]);
    assert.equal(c.length, w.frames, w.n);
    assert.ok(c.every(([q]) => Number.isInteger(q) && q <= P[w.id].steps) && c.at(-1)[0] === P[w.id].steps, w.n);
  }
}
// two controls in one place only where one gives way to the other
const swap = new Set(["filterModeKnob", "filterXpanderModeMenu", "filter2PoleBPBlendButton", "filter2PolePushButton", "filter4PoleXpanderButton"]);
const live = W.filter((w) => !["label", "led", "title"].includes(w.k));
for (const a of live) for (const b of live) {
  if (a.n >= b.n || (a.page && b.page && a.page !== b.page) || (swap.has(a.n) && swap.has(b.n))) continue;
  assert.ok(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y, `${a.n} over ${b.n}`);
}
// the pictures that follow values: inside their frames whatever the values; the filter shows one set at a time
const at = Object.fromEntries(P.map((p, i) => [p.key, i])), steps = (k) => P[at[k]].steps;
for (let t = 0; t < 2000; t++) {
  const v = P.map((p) => (t % 3 ? Math.floor(Math.random() * (p.steps + 1)) : t % 2 ? p.steps : 0)), q = (k) => { assert.ok(k in at, k); return v[at[k]]; };
  for (const [n, f] of Object.entries(labelFrames(q, steps))) assert.ok(by[n] && Number.isInteger(f) && f >= 0 && f <= by[n].frames, `${n} ${f}`);
  const s = filterShown(q);
  assert.ok(Object.keys(s).every((n) => by[n]) && s.filterModeKnob !== s.filterXpanderModeMenu && s.filter2PolePushButton !== s.filter4PoleXpanderButton);
}
assert.ok(!fs.readFileSync(new URL("art/background.svg", D), "utf8").includes('d="M246.629 19.1035'), "OB-Xf's logo is in the background");
console.log(`panel_test: ${W.length} widgets, 103 live parameters, all passed`);
