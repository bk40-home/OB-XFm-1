// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The live link with an OB-X FM-1: the firmware's messages (app/ui/ox_link.c says what each is), the same for the simulator and a
// real one. No DOM, no clock of its own: the page hands in what comes (heard) and calls tick() about 60 times a second.
//
//   const link = new Link(params, { send(bytes), onWhole(state), onOne(id, value), onRefused(cmd, id, why), now })
//   link.start()  link.stop()  link.heard(bytes)  link.tick()
//   link.set(id, value)   one thing: a parameter by its number, or ID.HOME + knob, ID.TEMPO, ID.UNI, ID.STAR
//   link.go(bank, slot)   link.step(by)   link.play({ name, q, home })
//   link.state            { bank, slot, slots, edited, star, tempo, uni, name, q, home }, null until the first answer
//   link.values           what the other side has, by id: to put right a control that ignored a report while it was held
//
// What is set goes out at most every GAP_MS, the newest value of each. What is set before the first answer waits for it, and is
// then put on top of the sound that is there.

export const N = 104, FACTORY_BANKS = 5, NONE = 255;
export const ID = { HOME: N, TEMPO: N + 4, UNI: N + 5, STAR: N + 6, EDITED: N + 7, COUNT: N + 8 };
export const CMD = { PLAY: 20, ON: 21, SET: 22, GO: 23, STEP: 24, IS: 82, ONE: 83, ACK: 95 };
export const WHY = ["", "not understood", "refused", "busy: lift the keys", "a flash error"];
export const GAP_MS = 33, RENEW_MS = 10000, ANSWER_MS = 1000;

const HEAD = [0xf0, 0x7d, 0x4f, 0x58];
export function frame(cmd, data = []) {
  let s = cmd;
  for (const b of data) s += b;
  return Uint8Array.from([...HEAD, cmd, ...data, -s & 127, 0xf7]);
}
/** one of ours with a good sum: { cmd, data }; else null */
export function parse(m) {
  if (m.length < 7 || HEAD.some((b, i) => m[i] !== b) || m[m.length - 1] !== 0xf7) return null;
  let s = 0;
  for (let i = 4; i < m.length - 1; i++) s += m[i];
  return s & 127 ? null : { cmd: m[4], data: m.slice(5, -2) };
}

// the 160-byte record (docs/PATCHES.md) in 7 bits: 7 bytes after a byte with their top bits
const REC = { size: 160, name: 2, nameLen: 32, home: 34, params: 38 };
export function pack(params, { name, q, home = [NONE, NONE, NONE, NONE] }) {
  const r = new Uint8Array(REC.size);
  r[0] = 1;
  for (let i = 0; i < Math.min(name.length, REC.nameLen); i++) r[REC.name + i] = name.charCodeAt(i);
  r.set(home, REC.home);
  let acc = 0, n = 0, o = REC.params;
  params.forEach((p, i) => {
    acc |= q[i] << n;
    n += 32 - Math.clz32(p.steps);
    for (; n >= 8; n -= 8, acc >>>= 8) r[o++] = acc & 255;
  });
  if (n) r[o] = acc & 255;
  const out = [];
  for (let i = 0; i < r.length; i += 7) {
    const g = [...r.subarray(i, i + 7)];
    out.push(g.reduce((t, b, k) => t | (b >> 7) << k, 0), ...g.map((b) => b & 127));
  }
  return out;
}
export function unpack(params, d) {
  const r = [];
  for (let i = 0; i < d.length; i += 8) for (let k = 1; k < 8 && i + k < d.length; k++) r.push(d[i + k] | (d[i] >> (k - 1) & 1) << 7);
  const end = r.indexOf(0, REC.name);
  let acc = 0, n = 0, o = REC.params;
  return {
    name: String.fromCharCode(...r.slice(REC.name, Math.min(end, REC.name + REC.nameLen))),
    home: r.slice(REC.home, REC.home + 4),
    q: params.map((p) => {
      const bits = 32 - Math.clz32(p.steps);
      for (; n < bits; n += 8) acc |= r[o++] << n;
      const v = acc & ((1 << bits) - 1);
      acc >>>= bits;
      n -= bits;
      return v;
    }),
  };
}

export class Link {
  constructor(params, { send, onWhole = () => {}, onOne = () => {}, onRefused = () => {}, now = () => performance.now() }) {
    Object.assign(this, { params, send, onWhole, onOne, onRefused, now, on: false, state: null, values: null });
    this.waiting = new Map();             // id -> the value to send
    this.sentAt = -Infinity;
    this.renewAt = this.answerBy = Infinity;
  }
  start() { this.on = true; this.state = this.values = null; this.ask(); }
  stop() {
    if (this.on) this.send(frame(CMD.ON, [0]));
    this.on = false;
    this.state = this.values = null;
    this.waiting.clear();
  }
  ask() {
    this.send(frame(CMD.ON, [1]));
    this.renewAt = this.now() + RENEW_MS;
    this.answerBy = this.now() + ANSWER_MS;
  }
  set(id, value) {
    this.waiting.set(id, value);
    if (this.values) this.values[id] = value;
    this.tick();
  }
  // another sound: what was still to be sent belongs to the one before. Its 82 is looked for, as start()'s is
  other(cmd, data) {
    this.waiting.clear();
    this.send(frame(cmd, data));
    this.answerBy = this.now() + ANSWER_MS;
  }
  go(bank, slot) { this.other(CMD.GO, [bank, slot]); }
  step(by) { this.other(CMD.STEP, [by & 127]); }
  play(patch) { this.other(CMD.PLAY, pack(this.params, patch)); }

  tick() {
    if (!this.on) return;
    const t = this.now();
    if (t >= this.renewAt || t >= this.answerBy) this.ask();
    if (!this.values || !this.waiting.size || t - this.sentAt < GAP_MS) return;
    this.sentAt = t;
    for (const [id, v] of this.waiting) this.send(frame(CMD.SET, [id, v >> 7, v & 127]));
    this.waiting.clear();
  }

  heard(bytes) {
    const m = this.on && parse(bytes);
    if (!m) return;
    const d = m.data;
    if (m.cmd === CMD.IS) {
      const p = unpack(this.params, d.subarray(7));
      const s = { bank: d[0], slot: d[1], slots: d[2] + 1, edited: !!(d[3] & 1), star: !!(d[3] & 2), tempo: d[4] << 7 | d[5], uni: d[6], ...p };
      this.answerBy = Infinity;
      this.values = [...p.q, ...p.home, s.tempo, s.uni, +s.star, +s.edited];
      this.state = s;
      for (const [id, v] of this.waiting) this.keep(id, v);
      this.onWhole(s);
    } else if (m.cmd === CMD.ONE && this.values && d[0] < ID.COUNT) {
      const v = d[1] << 7 | d[2];
      if (this.waiting.has(d[0])) return;  // (set here since: that goes out next)
      this.keep(d[0], v);
      this.onOne(d[0], v);
    } else if (m.cmd === CMD.ACK && d[3] && (d[0] === CMD.PLAY || (d[0] >= CMD.ON && d[0] <= CMD.STEP))) {
      this.onRefused(d[0], d[1], WHY[d[3]] ?? "error " + d[3]);
    } else if (m.cmd === CMD.ACK && d[0] === CMD.PLAY) {
      this.ask();                          // (played: a sound near the one before comes as single changes, so ask for the whole)
    }
  }
  keep(id, v) {
    const s = this.state;
    this.values[id] = v;
    if (id < N) s.q[id] = v;
    else if (id < ID.TEMPO) s.home[id - N] = v;
    else if (id === ID.TEMPO) s.tempo = v;
    else if (id === ID.UNI) s.uni = v;
    else if (id === ID.STAR) s.star = !!v;
    else s.edited = !!v;
  }
}
/** "F1", "U3" */
export const bankName = (b) => (b < FACTORY_BANKS ? "F" + (b + 1) : "U" + (b - FACTORY_BANKS + 1));
