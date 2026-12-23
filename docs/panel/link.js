// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The live link with an OB-X FM-1: the firmware's messages (app/ui/ox_link.c says what each is), the same for the simulator and a
// real one. No DOM, no clock of its own: the page hands in what comes (heard) and calls tick() about 60 times a second.
//
//   const link = new Link(params, { send(bytes), onWhole(state), onOne(id, value), onRefused(cmd, id, why), now })
//   link.start()  link.stop()  link.heard(bytes)  link.tick()
//   link.set(id, value)   one thing: a parameter by its number, or ID.HOME + knob, ID.TEMPO, ID.UNI, ID.STAR
//   link.go(bank, slot)   link.step(by)   link.play({ name, q, home })
//   link.list()           the patch list on its screen
//   link.state            { bank, slot, slots, edited, star, tempo, uni, channel, name, q, home }, null until the first answer
//                         (channel: the MIDI channel it listens to, 0 all, 1 .. 16)
//   link.values           what the other side has, by id: to put right a control that ignored a report while it was held
//   link.sound            { name, q, home }: what plays there, for another link's play() or save()
//   link.quiet            for how many ms it has not answered; 0: it does
//   await link.save(bank, slot, patch, { onBusy(), onWait(), cancelled() })    written, read back the same, and gone to; else it throws
//   await link.names(bank, slots, { onWait() })                        the names in a bank, null where a slot is empty
//                         (these two go through alone(fn, options), if given: library.js's onWire, so that the library page waits)
//
// What is set goes out at most every GAP_MS, the newest value of each. What is set before the first answer waits for it, and is
// then put on top of the sound that is there.

export const N = 104, FACTORY_BANKS = 5, NONE = 255;
export const ID = { HOME: N, TEMPO: N + 4, UNI: N + 5, STAR: N + 6, EDITED: N + 7, COUNT: N + 8 };
export const CMD = { READ: 17, WRITE: 18, PLAY: 20, ON: 21, SET: 22, GO: 23, STEP: 24, LIST: 25, SLOT: 81, IS: 82, ONE: 83, ACK: 95 };
export const WHY = ["", "not understood", "refused", "busy: lift the keys", "a flash error"];
export const GAP_MS = 33, RENEW_MS = 10000, ANSWER_MS = 1000;
const CROSS_MS = 400;              // a whole this soon after a value went out may have been on its way already, without it
const SAVE_MS = 4000, BUSY_MS = 300, BUSY_TRIES = 50;       // (a bank's flash written: under a second; as the library page waits)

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
export function pack(params, { name, q, home = [NONE, NONE, NONE, NONE], star = false }) {
  const r = new Uint8Array(REC.size);
  r[0] = 1;
  r[1] = +star;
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
  constructor(params, { send, onWhole = () => {}, onOne = () => {}, onRefused = () => {}, now = () => performance.now(), alone = (fn) => fn() }) {
    Object.assign(this, { params, send, onWhole, onOne, onRefused, now, alone, on: false, state: null, values: null });
    this.waiting = new Map();             // id -> the value to send
    this.gone = new Map();                // id -> when its value went out last
    this.waits = new Set();               // answers looked for: { take(message), by, ms, ok, no }
    this.askedAt = null;                  // the first 21 since the last answer
    this.sentAt = -Infinity;
    this.renewAt = this.answerBy = Infinity;
  }
  start() { this.on = true; this.state = this.values = null; this.ask(); }
  stop() {
    if (this.on) this.send(frame(CMD.ON, [0]));
    this.on = false;
    this.state = this.values = null;
    this.waiting.clear();
    this.gone.clear();
    this.askedAt = null;
    for (const w of [...this.waits]) this.settle(w, w.no, new Error("the link was closed"));
  }
  ask() {
    this.askedAt ??= this.now();
    this.send(frame(CMD.ON, [1]));
    this.renewAt = this.now() + RENEW_MS;
    this.answerBy = this.now() + ANSWER_MS;
  }
  set(id, value) {
    this.waiting.set(id, value);
    if (this.values) this.keep(id, value);
    this.tick();
  }
  // another sound: what was still to be sent belongs to the one before. Its 82 is looked for, as start()'s is
  other(cmd, data) {
    this.waiting.clear();
    this.gone.clear();
    this.send(frame(cmd, data));
    this.answerBy = this.now() + ANSWER_MS;
  }
  go(bank, slot) { this.other(CMD.GO, [bank, slot]); }
  step(by) { this.other(CMD.STEP, [by & 127]); }
  list() { this.other(CMD.LIST, []); }
  play(patch) { this.other(CMD.PLAY, pack(this.params, patch)); }

  get sound() { return this.values && { name: this.state.name, q: this.values.slice(0, N), home: this.values.slice(ID.HOME, ID.TEMPO) }; }
  get quiet() { return this.askedAt === null ? 0 : this.now() - this.askedAt; }

  // ---- slots: the library page's messages (app/ui/ox_library.c). take(message): undefined, or what the wait was for
  settle(w, fn, x) { this.waits.delete(w); fn(x); }
  wait(take, ms, why) { return new Promise((ok, no) => this.waits.add({ take, ms, by: this.now() + ms, ok, no, why })); }
  acked(cmd, bank, slot) {
    return this.wait((m) => (m.cmd === CMD.ACK && m.data[0] === cmd && m.data[1] === bank && m.data[2] === slot ? m.data[3] : undefined), SAVE_MS, "no answer");
  }
  read(bank, from, n) {                    // n records as they come over the wire, null: empty
    const got = new Map();
    const all = this.wait(({ cmd, data: d }) => {
      if (cmd === CMD.ACK && d[0] === CMD.READ && d[1] === bank && d[2] === from) throw new Error(WHY[d[3]] ?? "error " + d[3]);
      if (cmd !== CMD.SLOT || d[0] !== bank || d[1] < from || d[1] >= from + n) return undefined;
      got.set(d[1], d.length > 2 ? d.slice(2) : null);
      return got.size === n ? Array.from({ length: n }, (_, i) => got.get(from + i)) : undefined;
    }, SAVE_MS, "the read stopped");
    this.send(frame(CMD.READ, [bank, from, n >= 128 ? 0 : n]));
    return all;
  }
  // its turn may come after the link was closed: then nothing would ever answer
  turn(fn, opts) { return this.alone(() => { if (!this.on) throw new Error("the link was closed"); return fn(); }, opts); }
  async names(bank, slots = 128, opts = {}) { return (await this.turn(() => this.read(bank, 0, slots), opts)).map((r) => r && unpack(this.params, r).name); }
  save(bank, slot, patch, opts = {}) { return this.turn(() => this.write(bank, slot, patch, opts), opts); }
  async write(bank, slot, patch, { onBusy = () => {}, cancelled = () => false }) {
    const rec = pack(this.params, patch);
    for (let n = 0, st = 3; st; n++) {
      const ack = this.acked(CMD.WRITE, bank, slot);
      this.send(frame(CMD.WRITE, [bank, slot, ...rec]));
      st = await ack;
      if (!st) break;
      if (st !== 3) throw new Error(WHY[st] ?? "error " + st);
      if (n >= BUSY_TRIES) throw new Error("still sounding: lift the keys and the pedal, then save again");
      onBusy();
      await this.wait(() => undefined, BUSY_MS, null);
      if (cancelled()) throw new Error("not saved");
    }
    const [back] = await this.read(bank, slot, 1);          // (the read is also what makes the FM-1 keep it)
    if (!back || back.length !== rec.length || rec.some((b, i) => b !== back[i])) throw new Error("the slot does not read back the same");
    this.go(bank, slot);
  }

  tick() {
    if (!this.on) return;
    const t = this.now();
    for (const w of [...this.waits]) if (t >= w.by) { if (w.why) this.settle(w, w.no, new Error(w.why)); else this.settle(w, w.ok); }
    if (t >= this.renewAt || t >= this.answerBy) this.ask();
    if (!this.values || !this.waiting.size || t - this.sentAt < GAP_MS) return;
    this.sentAt = t;
    for (const [id, v] of this.waiting) { this.send(frame(CMD.SET, [id, v >> 7, v & 127])); this.gone.set(id, t); }
    this.waiting.clear();
  }

  heard(bytes) {
    const m = this.on && parse(bytes);
    if (!m) return;
    const d = m.data;
    for (const w of [...this.waits]) {
      try {
        const x = w.take(m);
        if (x !== undefined) this.settle(w, w.ok, x);
        else if (w.why && m.cmd === CMD.SLOT) w.by = this.now() + w.ms;      // (a bank on its way)
      } catch (e) { this.settle(w, w.no, e); }
    }
    if (m.cmd === CMD.IS) {
      const p = unpack(this.params, d.subarray(7));
      const s = { bank: d[0], slot: d[1], slots: d[2] + 1, edited: !!(d[3] & 1), star: !!(d[3] & 2), channel: d[3] >> 2, tempo: d[4] << 7 | d[5], uni: d[6], ...p };
      const was = this.state;              // the same sound, but older than what was just sent: that goes out again
      if (was && was.bank === s.bank && was.slot === s.slot && was.name === s.name) {
        for (const [id, t] of this.gone) if (this.now() - t < CROSS_MS && !this.waiting.has(id)) this.waiting.set(id, this.values[id]);
      }
      this.gone.clear();
      this.answerBy = Infinity;
      this.askedAt = null;
      this.values = [...p.q, ...p.home, s.tempo, s.uni, +s.star, +s.edited];
      this.state = s;
      for (const [id, v] of this.waiting) this.keep(id, v);
      this.onWhole(s);
    } else if (m.cmd === CMD.ONE && this.values && d[0] < ID.COUNT) {
      const v = d[1] << 7 | d[2];
      if (this.waiting.has(d[0])) return;  // (set here since: that goes out next)
      this.gone.delete(d[0]);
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
