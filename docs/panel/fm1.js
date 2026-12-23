// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The small FM-1 under the panel: fm1-base's drawing (sim/fm1panel.js) with the simulator's screen and lights, its knobs, buttons and
// keys, and the computer's keys as notes. No link here: it only hands on what a hand does.
//
//   const fm1 = createFm1(host, { onInput(message) })     message: base/web/emu/worklet.js's
//   fm1.frame(m)      a frame of the worklet's: the screen, the lights
//   fm1.press("SAVE") a button, down and up
//   fm1.held()        the messages for what is down now and MASTER, for a simulator just started
import { fm1Panel, PANEL_BTN as B } from "./sim/fm1panel.js";
export { B as BUTTONS };                              // a button's bit in the "buttons" mask

const NOTES = "zsxdcfvbhnjmq2w3e4rt6y7ui9o";          // a piano on two rows, the FM-1's 27 keys: Z = F3, Q = the F above
const CLICK_MS = 60;                                  // a click is down this long at least: the firmware looks every 16 ms

export function createFm1(host, { onInput }) {
  const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg"), screen = document.createElement("canvas");
  svg.setAttribute("viewBox", "0 0 1000 640");
  screen.width = screen.height = 240;
  screen.setAttribute("role", "img");
  screen.setAttribute("aria-label", "The FM-1's screen");
  host.classList.add("fm1");
  host.append(svg, screen);
  const P = fm1Panel(svg), g2 = screen.getContext("2d"), img = g2.createImageData(240, 240);
  let master = 2800;

  // ---- keys and buttons: who holds which
  const held = { keys: new Map(), buttons: new Map() }, mask = { keys: 0, buttons: 0 };
  function sync(kind) {
    let m = 0;
    for (const bit of held[kind].values()) m |= 1 << bit;
    if (m === mask[kind]) return;
    mask[kind] = m;
    onInput({ type: kind, mask: m });
    const all = kind === "keys" ? P.keys : P.buttons;
    all.forEach((x, i) => { x.g.classList.toggle("held", !!(m >>> i & 1)); if (kind === "buttons") x.g.setAttribute("aria-pressed", !!(m >>> i & 1)); });
  }
  const since = new Map();
  function down(kind, who, bit) { held[kind].set(who, bit); since.set(who, performance.now()); sync(kind); }
  function up(kind, who) {
    const t = since.get(who), left = CLICK_MS - (performance.now() - t);
    const go = () => { if (since.get(who) === t && held[kind].delete(who)) sync(kind); };
    if (left > 0) setTimeout(go, left); else go();
  }
  function wire(kind, x, bit) {
    const e = x.g;
    e.setAttribute("role", "button");
    e.setAttribute("aria-label", x.name);
    e.setAttribute("tabindex", kind === "buttons" ? 0 : -1);
    e.addEventListener("pointerdown", (ev) => { if (ev.button) return; ev.preventDefault(); e.setPointerCapture(ev.pointerId); down(kind, "p" + ev.pointerId, bit); });
    for (const t of ["pointerup", "pointercancel"]) e.addEventListener(t, (ev) => up(kind, "p" + ev.pointerId));
    e.addEventListener("keydown", (ev) => { if ((ev.key === " " || ev.key === "Enter") && !ev.repeat) { ev.preventDefault(); down(kind, "f" + ev.key, bit); } });
    e.addEventListener("keyup", (ev) => up(kind, "f" + ev.key));
  }
  P.buttons.forEach((b) => wire("buttons", b, b.bit));
  P.keys.forEach((k, i) => wire("keys", k, i));
  addEventListener("keydown", (e) => {
    if (e.ctrlKey || e.metaKey || e.altKey || e.target.closest?.("input, textarea, dialog, .fields")) return;
    const k = NOTES.indexOf(e.key.toLowerCase());
    if (k < 0 || e.key.length !== 1) return;
    e.preventDefault();                               // (in one of the panel's lists too: letters play, arrows choose)
    if (!e.repeat) down("keys", e.code, k);
  });
  addEventListener("keyup", (e) => up("keys", e.code));
  addEventListener("blur", () => { for (const kind of ["keys", "buttons"]) { held[kind].clear(); sync(kind); } });

  // ---- the knobs: drag up and down, the wheel, the arrow keys
  const point = (k) => k.ind.setAttribute("transform", `rotate(${k.angle} ${k.x} ${k.y})`);
  function turn(k, n) {
    if (!n) return;
    if (k.role === "master") {
      master = Math.max(0, Math.min(4096, master + n * 64));
      k.angle = -135 + 270 * master / 4096;
      k.g.setAttribute("aria-valuenow", Math.round(master / 40.96));
      onInput({ type: "master", value: master });
    } else {
      k.angle = (k.angle + 18 * n) % 360;
      onInput({ type: "enc", role: k.role, n });
    }
    point(k);
  }
  for (const k of Object.values(P.knobs)) {
    const e = k.g, vol = k.role === "master", px = vol ? 3 : 7;
    e.setAttribute("role", vol ? "slider" : "button");
    e.setAttribute("aria-label", k.name);
    e.setAttribute("tabindex", 0);
    if (vol) { k.angle = -135 + 270 * master / 4096; point(k); e.setAttribute("aria-valuenow", Math.round(master / 40.96)); }
    let y = null, acc = 0;
    e.addEventListener("pointerdown", (ev) => { if (ev.button) return; ev.preventDefault(); e.focus(); e.setPointerCapture(ev.pointerId); y = ev.clientY; acc = 0; });
    e.addEventListener("pointermove", (ev) => {
      if (y === null) return;
      acc += y - ev.clientY;
      y = ev.clientY;
      const n = Math.trunc(acc / px);
      acc -= n * px;
      turn(k, n);
    });
    for (const t of ["pointerup", "pointercancel"]) e.addEventListener(t, () => { y = null; });
    e.addEventListener("wheel", (ev) => { ev.preventDefault(); turn(k, ev.deltaY < 0 ? 1 : -1); }, { passive: false });
    e.addEventListener("keydown", (ev) => {
      const n = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 5, PageDown: -5 }[ev.key];
      if (n) { ev.preventDefault(); turn(k, n); }
    });
  }

  return {
    frame(m) {
      P.lights(m.buttons, m.keys, m.dimButtons, m.dimKeys);
      if (!m.fb) return;
      for (let i = 0, o = 0; i < 57600; i++, o += 4) {      // RGB565, high byte first
        const v = m.fb[i], p = (v >> 8 | v << 8) & 0xffff;
        img.data[o] = (p >> 11) * 255 / 31;
        img.data[o + 1] = (p >> 5 & 63) * 255 / 63;
        img.data[o + 2] = (p & 31) * 255 / 31;
        img.data[o + 3] = 255;
      }
      g2.putImageData(img, 0, 0);
    },
    press(name) { down("buttons", "x" + name, B[name]); up("buttons", "x" + name); },
    held: () => [{ type: "master", value: master }, { type: "keys", mask: mask.keys }, { type: "buttons", mask: mask.buttons }],
  };
}
