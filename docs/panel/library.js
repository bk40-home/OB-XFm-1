// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The panel and the library page (docs/library.html; its side: library/adapter-obxfm1.js), two pages of one address. No DOM.
//
//   await onWire(fn, { onWait(), cancelled() })     fn() while the other page is off the FM-1's wire: a message and its answer are never
//                         mixed with the other page's. Where a browser has no locks: at once
//
//   const lib = createLibrary({ onEdit(name, where), onTaken(), onShow(here), onLost(name) })
//       Edit there gives a patch: onEdit answers "" to take it, or why not. onTaken: it is waiting to be
//       played, which lib.whole() does, and sees that it arrived
//   lib.whole(link, { edited })     link.js's Link that leads, at each whole sound of its:  lib.now(link) after each single change
//   lib.doubt()           another side leads from here on: its next sound is the library's only if it is the same
//   lib.here              { name, where } while what plays is the library's patch, edited or not; else null
//   lib.undo(link)        the patch again as the library has it
//   await lib.keep(link)  back into the slot it came from: the library's words for it; throws with its reason
//
// It is no longer the library's once another patch is loaded (one that is not edited, with another sound): Keep must not put
// that into the slot. After a SAVE it still is: the same sound.
// The messages: { type: "edit", id, from, patch: { name, q, home }, where, back } to the panel; "ready", "got" id, "no" id why, and
// "keep" id from patch back to the library; "kept" id say, "refused" id why from it. back is the library's own, returned as it came.

const CHANNEL = "obxfm1-editor", WIRE = "obxfm1-wire", N = 104;
const KEEP_MS = 2000, TRIES = 3, WAIT_MS = 300;

export async function onWire(fn, { onWait = () => {}, cancelled = () => false } = {}) {
  const locks = globalThis.navigator?.locks;
  if (!locks) return fn();
  const stop = new AbortController(), t0 = performance.now();
  let mine = false, said = false;
  const look = setInterval(() => {
    if (cancelled()) stop.abort();
    else if (!said && performance.now() - t0 >= WAIT_MS) { said = true; onWait(); }
  }, 100);
  try {
    return await locks.request(WIRE, { signal: stop.signal }, () => { mine = true; clearInterval(look); return fn(); });
  } catch (e) {
    if (mine) throw e;
    if (stop.signal.aborted) throw new Error("not saved");
    return fn();                           // (locks are refused here)
  } finally { clearInterval(look); }
}

const byte = (x) => Number.isInteger(x) && x >= 0 && x <= 255;
const good = (p) => !!p && typeof p.name === "string" && Array.isArray(p.q) && p.q.length === N && p.q.every((x) => Number.isInteger(x) && x >= 0 && x < 8192) &&
  Array.isArray(p.home) && p.home.length === 4 && p.home.every(byte);
const sound = (q) => q.join();

export function createLibrary({ onEdit = () => "", onTaken = () => {}, onShow = () => {}, onLost = () => {} } = {}) {
  const ch = typeof BroadcastChannel === "function" ? new BroadcastChannel(CHANNEL) : null;
  let job = null;                          // the library's patch: { id, from, back, patch, where, there, tries, last }
  let doubt = false, asked = null;         // asked: a Keep waiting for its answer

  const lib = {
    get here() { return job?.there ? { name: job.patch.name, where: job.where } : null; },
    whole(link, { edited }) {
      if (!job) return;
      const s = link.sound, now = sound(s.q);
      if (!job.there) {
        if (now === sound(job.patch.q) && s.name === job.patch.name) { job.there = true; job.last = now; doubt = false; onShow(lib.here); }
        else if (job.tries++ < TRIES) link.play(job.patch);
        else { const { name } = job.patch; drop(); onLost(name); }
        return;
      }
      if (now !== job.last && (doubt || !edited)) drop();
      else job.last = now;
      doubt = false;
    },
    now(link) { if (job?.there && link.sound) job.last = sound(link.sound.q); },
    doubt() { doubt = true; },
    undo(link) { if (job) link.play(job.patch); },
    async keep(link) {
      if (!lib.here || !link.sound) throw new Error("nothing from the library is playing");
      if (asked) throw new Error("the library is still at the last one");
      const mine = job, patch = structuredClone(link.sound);
      try {
        const say = await new Promise((ok, no) => {
          asked = { id: mine.id, ok, no };
          setTimeout(() => no(new Error("the library page does not answer: is it closed? SAVE keeps the sound in a slot")), KEEP_MS);
          ch.postMessage({ type: "keep", id: mine.id, from: mine.from, patch, back: mine.back });
        });
        mine.patch = patch;                // (UNDO: as the library has it now)
        return say;
      } finally { asked = null; }
    },
    close() { ch?.close(); },
  };
  function drop() { job = null; doubt = false; onShow(null); }

  if (ch) {
    ch.onmessage = ({ data: m }) => {
      if (m?.type === "edit") {
        const why = good(m.patch) ? onEdit(m.patch.name, String(m.where ?? "")) : "the panel page does not know that patch: load both pages again";
        if (why) { ch.postMessage({ type: "no", id: m.id, why }); return; }
        const { name, q, home } = m.patch;
        job = { id: m.id, from: m.from, back: m.back, patch: { name, q, home }, where: String(m.where ?? ""), there: false, tries: 0, last: "" };
        onShow(null);
        ch.postMessage({ type: "got", id: m.id });
        onTaken();
      } else if (asked && m?.id === asked.id) {
        if (m.type === "kept") asked.ok(String(m.say));
        else if (m.type === "refused") asked.no(new Error(String(m.why)));
      }
    };
    ch.postMessage({ type: "ready" });
  }
  return lib;
}
