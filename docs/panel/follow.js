// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// Linked to an FM-1: the FM-1 plays and leads, and the muted simulator is kept the same as it, so that its screen, scope, lights
// and voices show what the FM-1 does. What a hand does on the simulator goes to the FM-1. No DOM; both links are link.js's.
//
//   const f = new Follow(sim, fm, { keep, now, onLost })
//       sim, fm    the two Links. Their callbacks call f.simWhole() f.simOne(id, v) f.fmWhole() f.fmOne(id, v)
//       keep       the page's sound ({ name, q, home }), to play on the FM-1 in place of its own; null: the FM-1's is taken
//       onLost()   keep did not reach the FM-1: its own sound is taken
//   f.set(id, v)   a hand on the page: to both
//   f.tick()       now and then: what got no answer again
//
// The rule against the two chasing each other: a difference in the simulator is a hand's only while `same` is true, that is when
// it has been the FM-1's copy since. While it is being brought to the FM-1's, its reports are not passed on.
// Not copied: the star and the user banks (the simulator has its own), and the settings the link does not carry.
import { ID } from "./link.js";

const AGAIN_MS = 1500, TRIES = 3;
const place = (s) => s.bank << 8 | s.slot;
const key = (x) => JSON.stringify([x.name, x.q, x.home]);

export class Follow {
  constructor(sim, fm, { keep = null, now = () => performance.now(), onLost = () => {} } = {}) {
    Object.assign(this, { sim, fm, now, onLost });
    this.keep = keep;
    this.keepTries = 0;
    this.same = false;
    this.aim = null;                      // the place the simulator was sent to, until it says it is there
    this.moving = null;                   // the place the FM-1 was sent to, by a hand on the simulator
    this.by = this.movingBy = 0;
    this.played = "";                     // the sound last played on the simulator, and how often in a row
    this.tries = 0;
  }
  set(id, v) { this.fm.set(id, v); if (id !== ID.STAR) this.sim.set(id, v); }

  // ---- from the FM-1
  fmWhole() {
    if (this.keep) {
      if (key(this.fm.sound) === key(this.keep)) this.keep = null;
      else if (this.keepTries++ < TRIES) { this.fm.play(this.keep); return; }
      else { this.keep = null; this.onLost(); }
    }
    if (this.moving !== null) {
      if (place(this.fm.state) !== this.moving && this.now() < this.movingBy) return;      // (where it was before)
      this.moving = null;
    }
    this.follow();
  }
  fmOne(id, v) { if (id < ID.STAR && !this.keep) this.sim.set(id, v); }

  // ---- from the simulator
  simWhole() {
    const s = this.sim.state;
    if (this.aim !== null && place(s) !== this.aim && this.now() < this.by) return;        // (where it was before)
    this.aim = null;
    if (this.same && this.fm.state && place(s) !== place(this.fm.state)) {                 // PRESET, or the browser, on it
      this.moving = place(s);
      this.movingBy = this.now() + AGAIN_MS;
      this.fm.go(s.bank, s.slot);
    } else this.follow();
  }
  simOne(id, v) { if (this.same && id !== ID.EDITED) this.fm.set(id, v); }

  // ---- the simulator made the same: the place, then what is still different there
  follow() {
    const { sim, fm } = this, f = fm.state, s = sim.state;
    if (!f || !s || this.keep) return;
    for (const id of [ID.TEMPO, ID.UNI]) if (sim.values[id] !== fm.values[id]) sim.set(id, fm.values[id]);
    if (place(s) !== place(f)) {
      this.wait(place(f));
      sim.go(f.bank, f.slot);
      return;
    }
    const want = key(fm.sound);
    if (key(sim.sound) !== want) {
      this.tries = want === this.played ? this.tries + 1 : 1;
      this.played = want;
      if (this.tries <= TRIES) { this.wait(null); sim.play(fm.sound); return; }
    }
    this.played = "";
    this.same = true;
  }
  wait(aim) { this.same = false; this.aim = aim; this.by = this.now() + AGAIN_MS; }
  tick() {
    if (this.moving !== null && this.now() >= this.movingBy) { this.moving = null; this.follow(); }      // (it did not go: the FM-1 leads)
    if (this.same || !this.by || this.now() < this.by) return;
    this.by = this.now() + AGAIN_MS;
    this.aim = null;
    this.follow();
  }
}
