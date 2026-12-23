// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The FM-1 on USB, by Web MIDI (Chrome, Edge): found by a name that could be one and by its answer to "who are you"
// (app/ui/ox_library.c 16), so one with another firmware is never written to.
//
//   const usb = createDevice({ onFound(usb), onLost(), onMessage(bytes), onPlayed(bytes) })
//   await usb.open()       asks the browser for MIDI once, then looks; throws where there is none or it was not allowed
//   await usb.find(ms)     true as soon as there is one
//   usb.here  usb.name  usb.version  usb.send(bytes)
//   onMessage: what the FM-1 sends.   onPlayed: what the MIDI input chosen under "MIDI ports" plays
import { frame, parse } from "./link.js";

const NAMES = /OB-X|FM-1|M-VAVE/i, PRODUCT = "OB-X FM-1", WHO = 16, IS = 80;
/** the ports chosen under "MIDI ports" (sim/parts/midi.js keeps them so): { in, out } */
export function chosenPorts() {
  try { return JSON.parse(localStorage.getItem("obxfm1-emu-midi") || "{}"); } catch { return {}; }
}

export function createDevice({ onFound = () => {}, onLost = () => {}, onMessage = () => {}, onPlayed = () => {} }) {
  let access = null, opening = null, inp = null, out = null;
  const usb = { here: false, name: "", version: "", open, find, send };

  function lost() {
    if (!usb.here) return;
    usb.here = false;
    inp = out = null;
    onLost();
  }
  function send(bytes) {
    try { out?.send(bytes); } catch { lost(); }
  }
  function heard(port, bytes) {
    const m = bytes[0] === 0xf0 && NAMES.test(port.name ?? "") ? parse(bytes) : null;
    if (m?.cmd === IS && !usb.here) {
      const [product, version = ""] = String.fromCharCode(...m.data).split("\0");
      const to = [...access.outputs.values()].filter((o) => o.state === "connected");
      if (product !== PRODUCT) return;
      out = to.find((o) => o.name === port.name) ?? to.find((o) => NAMES.test(o.name ?? ""));
      if (!out) return;
      inp = port;
      Object.assign(usb, { here: true, name: port.name, version: /^\d+$/.test(version) ? (+version).toString(16).padStart(8, "0") : version });
      onFound(usb);
    } else if (port === inp) onMessage(bytes);
    else if (port.name === chosenPorts().in) onPlayed(bytes);
  }
  function look() {
    if (usb.here && (inp.state !== "connected" || out.state !== "connected")) lost();
    for (const p of access.inputs.values()) p.onmidimessage ??= (e) => heard(p, e.data);
    if (usb.here) return;
    for (const o of access.outputs.values()) {
      if (o.state === "connected" && NAMES.test(o.name ?? "")) try { o.send(frame(WHO)); } catch { /* (another program has it) */ }
    }
  }
  function open() {
    opening ??= (async () => {
      if (!navigator.requestMIDIAccess) throw new Error("this browser has no Web MIDI: use Chrome or Edge");
      try { access = await navigator.requestMIDIAccess({ sysex: true }); } catch { throw new Error("MIDI was not allowed for this page"); }
      access.onstatechange = look;
      look();
    })().catch((e) => { opening = null; throw e; });
    return opening;
  }
  async function find(ms = 1500) {
    for (let t = 0; t < ms && !usb.here; t += 100) {
      if (t % 500 === 0) look();
      await new Promise((r) => setTimeout(r, 100));
    }
    return usb.here;
  }
  return usb;
}
