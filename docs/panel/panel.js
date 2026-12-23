// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kris Bishop (bk40-home). How each control is drawn and what its pictures' frames mean: from OB-Xf's
// src/gui and src/ObxfEditor.cpp (Copyright 2013-2025 by its authors and the Surge Synth Team's contributors). The shape of
// this module (drag, hold, setAll) is M-Vsynth2's sim/oxo/panel.js.
//
// OB-Xf's panel for the web: draws layout.json (tools/gen_panel.py) with OB-Xf's own art, scaled to its host. No engine here:
// the page hands values in and hears edits, so one panel serves the simulator and an FM-1. Values are the firmware's whole
// numbers, 0 .. params[id].steps.
//
//   const panel = createPanel(host, layout, { art, onChange(id, q), onButton(what), onSelect(slot), onNumber(), text(id, q) })
//   panel.set(id, q)   panel.setAll([q ..], device)   panel.setPatch({ bank, slot, slots, name })   panel.setVoices(mask)
//
// onButton: "prev" "next" "save" "undo" "init" "menu". onSelect: one of the bank's 128 slots, 0 up. text: the value's words
// (else the choice's own from the layout, or how far the knob is round). setAll's device: from the simulator or the FM-1, so a
// control in the user's hand, or let go less than HOLD_MS ago, keeps its value.

const TRAVEL = 250;      // px of drag for a knob's whole turn (JUCE's); Shift: a tenth of the speed
const HOLD_MS = 400;
const BUBBLE_MS = 900;

/** what the pictures beside the controls show, as OB-Xf's editor works it out: q by the parameter's key -> frame by widget */
export function labelFrames(q, steps) {
  const v = (k) => q(k) / steps(k), pw = Math.round(v("OscPW") * 46);
  const four = q("Filter4PoleMode"), xp = q("Filter4PoleXpander");
  return {
    osc1TriangleLabel: q("Osc1SawWave") || q("Osc1PulseWave") ? 0 : 1,
    osc2TriangleLabel: q("Osc2SawWave") || q("Osc2PulseWave") ? 0 : 1,
    osc1PulseLabel: pw,
    osc2PulseLabel: Math.min(pw + Math.round(v("Osc2PWOffset") * 46), 50),
    lfo1Wave2Label: Math.round(v("LFO1PW") * 24),
    lfo2Wave2Label: Math.round(v("LFO2PW") * 24),
    filterModeLabel: four ? (xp ? 3 : 2) : q("Filter2PoleBPBlend") ? 1 : 0,
    filterOptionsLabel: four ? 1 : 0,
  };
}
/** the filter's controls that take each other's place: widget -> shown */
export function filterShown(q) {
  const four = !!q("Filter4PoleMode"), xp = !!q("Filter4PoleXpander");
  return { filter2PoleBPBlendButton: !four, filter2PolePushButton: !four, filter4PoleXpanderButton: four,
           filterModeKnob: !(four && xp), filterXpanderModeMenu: four && xp };
}
/** a list's choices: [q, frame] (the bend ranges are knobs of 0.01 semitone on the FM-1: whole semitones here) */
export function listChoices(p) {
  const n = p.words ? p.steps : 48, by = p.steps / n;
  return Array.from({ length: n + 1 }, (_, i) => [i * by, i]);
}

export function createPanel(host, layout, cb = {}) {
  const P = layout.params, AT = Object.fromEntries(P.map((p, i) => [p.key, i]));
  const values = P.map((p) => p.init), touched = {}, views = P.map(() => []), els = {};
  const art = cb.art ?? "art/";
  let scale = 1, page = 1, group = 0, grouping = false, patch = { bank: "", slot: 0, slots: 128, name: "" }, held = null;

  const el = (tag, cls, parent) => { const e = document.createElement(tag); if (cls) e.className = cls; if (parent) parent.append(e); return e; };
  const frame = el("div", "obx-frame", host), root = el("div", "obx", frame);
  Object.assign(root.style, { width: layout.w + "px", height: layout.h + "px", backgroundImage: `url("${art}background.svg")` });
  const bubble = el("div", "obx-bubble", root);
  bubble.setAttribute("aria-hidden", "true");

  // ---- values
  const clamp = (id, v) => Math.max(0, Math.min(P[id].steps, Math.round(v)));
  const keyQ = (k) => values[AT[k]], keySteps = (k) => P[AT[k]].steps;
  function text(id, q = values[id]) {
    const t = cb.text?.(id, q);
    return t ?? P[id].words?.[q] ?? (100 * q / P[id].steps).toFixed(1) + " %";
  }
  function set(id, q) {
    values[id] = clamp(id, q);
    for (const f of views[id]) f(values[id]);
    derive();
  }
  function change(id, q) {
    q = clamp(id, q);
    touched[id] = performance.now();
    if (q === values[id]) return;
    set(id, q);
    cb.onChange?.(id, q);
  }
  let deriving = false;
  function derive() {                      // (once, however many values came together)
    if (deriving) return;
    deriving = true;
    queueMicrotask(() => {
      deriving = false;
      for (const [n, f] of Object.entries(labelFrames(keyQ, keySteps))) els[n]?.show(f);
      for (const [n, on] of Object.entries(filterShown(keyQ))) if (els[n]) els[n].e.hidden = !on;
    });
  }

  // ---- the value over a control
  let bubbleT = 0;
  function say(w, id) {
    bubble.textContent = `${P[id].name}  ${text(id)}`;
    const right = w.x > layout.w - 150, low = w.y < 40;
    Object.assign(bubble.style, { left: w.x + w.w / 2 + "px", top: (low ? w.y + w.h + 4 : w.y - 4) + "px",
                                  transform: `translate(${w.x < 80 ? "-20%" : right ? "-80%" : "-50%"}, ${low ? "0" : "-100%"})` });
    bubble.classList.add("on");
    clearTimeout(bubbleT);
    bubbleT = setTimeout(() => bubble.classList.remove("on"), BUBBLE_MS);
  }

  // ---- the pictures: one tall SVG a control, its frames one under the other
  function box(w, cls, tag = "div") {
    const e = el(tag, "obx-w " + cls, root);
    Object.assign(e.style, { left: w.x + "px", top: w.y + "px", width: w.w + "px", height: w.h + "px" });
    e.dataset.w = w.n;
    if (w.dim) e.classList.add("dim");
    return e;
  }
  function sprite(e, w) {
    const k = w.w / w.sw;
    e.style.backgroundImage = `url("${art}${w.pic}.svg")`;
    e.style.backgroundSize = `${w.w}px auto`;
    return (f) => { e.style.backgroundPositionY = -k * w.h * Math.max(0, Math.min(w.frames - 1, f)) + "px"; };
  }
  const layer = (e, w, n) => { const i = el("img", "", e); i.src = `${art}${w.pic}-layer${n}.svg`; i.alt = ""; i.draggable = false; return i; };
  function named(e, w, role) {
    if (role) e.setAttribute("role", role);
    e.setAttribute("aria-label", P[w.id].name);
    if (w.dim) { e.setAttribute("aria-disabled", "true"); e.title = P[w.id].name + ": not on the FM-1"; }
    else { e.tabIndex = 0; e.addEventListener("pointerenter", () => { if (!held) say(w, w.id); }); }
  }

  // ---- controls
  function dial(w) {                       // a knob or a slider
    const e = box(w, w.k === "knob" ? "knob" : "slide"), id = w.id, n = P[id].steps, across = w.k === "slider" && w.w > w.h;
    const fixed = layer(e, w, 1), moving = layer(e, w, 2);
    fixed.className = "fixed";
    named(e, w, "slider");
    e.setAttribute("aria-valuemin", 0);
    e.setAttribute("aria-valuemax", n);
    const room = (across ? w.w : w.h) - (w.fh ?? 0);
    views[id].push((q) => {
      const v = q / n;
      moving.style.transform = w.k === "knob" ? `rotate(${(v * 2 - 1) * 135}deg)` : across ? `translateX(${v * room}px)` : `translateY(${-v * room}px)`;
      e.setAttribute("aria-valuenow", q);
      e.setAttribute("aria-valuetext", text(id, q));
    });
    // the FM-1's own step (ox_turn): 1 %, a semitone of the pitches, one of a choice; Shift: the smallest there is
    const step = P[id].words ? 1 : n === 4000 ? 40 : 100;
    e.addEventListener("pointerdown", (ev) => {
      if (ev.button) return;
      ev.preventDefault();
      e.focus({ preventScroll: true });
      e.setPointerCapture(ev.pointerId);
      held = id;
      let at = values[id], was = across ? -ev.clientX : ev.clientY;
      const move = (m) => {
        const now = across ? -m.clientX : m.clientY;
        at = Math.max(0, Math.min(n, at + (was - now) / scale / TRAVEL * n * (m.shiftKey ? 0.1 : 1)));
        was = now;
        change(id, m.ctrlKey || m.metaKey ? Math.round(at / step) * step : at);
        say(w, id);
      };
      const up = () => {
        held = null;
        touched[id] = performance.now();
        e.removeEventListener("pointermove", move);
        for (const t of ["pointerup", "pointercancel"]) e.removeEventListener(t, up);
      };
      e.addEventListener("pointermove", move);
      for (const t of ["pointerup", "pointercancel"]) e.addEventListener(t, up);
      say(w, id);
    });
    e.addEventListener("wheel", (ev) => { ev.preventDefault(); change(id, values[id] + (ev.deltaY < 0 ? 1 : -1) * (ev.shiftKey ? 1 : step)); say(w, id); }, { passive: false });
    e.addEventListener("dblclick", () => { change(id, P[id].init); say(w, id); });
    e.addEventListener("keydown", (ev) => {
      const by = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 10, PageDown: -10 }[ev.key];
      const to = by ? values[id] + by * (ev.shiftKey ? 1 : step) : ev.key === "Home" ? 0 : ev.key === "End" ? n : ev.key === "Delete" ? P[id].init : null;
      if (to === null) return;
      ev.preventDefault();
      change(id, to);
      say(w, id);
    });
    return { e };
  }

  function press(e, down, act) {           // a button: its pressed picture, a click, Enter and Space
    let on = false;
    const show = (d) => { on = d; down(d); };
    e.addEventListener("pointerdown", (ev) => { if (!ev.button) show(true); });
    for (const t of ["pointerup", "pointerleave", "pointercancel"]) e.addEventListener(t, () => { if (on) show(false); });
    e.addEventListener("click", act);
  }

  function toggle(w) {                     // off, pressed; on, pressed
    const e = box(w, "btn", "button"), id = w.id, show = sprite(e, w);
    let down = 0;
    named(e, w);
    const draw = () => { show((values[id] ? 2 : 0) + down); e.setAttribute("aria-pressed", !!values[id]); };
    views[id].push(draw);
    if (!w.dim) press(e, (d) => { down = +d; draw(); }, () => { change(id, values[id] ? 0 : 1); say(w, id); });
    return { e };
  }
  function multi(w) {                      // each state, and pressed
    const e = box(w, "btn", "button"), id = w.id, show = sprite(e, w), n = P[id].steps + 1;
    let down = 0;
    named(e, w);
    const draw = () => { show(values[id] * 2 + down); e.setAttribute("aria-valuetext", text(id)); };
    views[id].push(draw);
    press(e, (d) => { down = +d; draw(); }, (ev) => { change(id, (values[id] + (ev.ctrlKey || ev.shiftKey ? n - 1 : 1)) % n); say(w, id); });
    return { e };
  }
  function list(w) {
    const e = box(w, "list"), id = w.id, show = sprite(e, w), choices = listChoices(P[id]), by = P[id].steps / (choices.length - 1);
    const sel = el("select", "", e);
    for (const [q] of choices) { const o = el("option", "", sel); o.value = q; o.textContent = cb.text?.(id, q) ?? P[id].words?.[q] ?? String(q / by); }
    sel.setAttribute("aria-label", P[id].name);
    e.addEventListener("pointerenter", () => say(w, id));
    views[id].push((q) => { const i = Math.round(q / by); show(i); sel.value = i * by; });
    sel.addEventListener("change", () => { change(id, +sel.value); say(w, id); });
    e.addEventListener("wheel", (ev) => { ev.preventDefault(); change(id, (Math.round(values[id] / by) + (ev.deltaY < 0 ? 1 : -1)) * by); say(w, id); }, { passive: false });
    return { e };
  }
  function button(w) {
    const e = box(w, "btn", "button"), show = sprite(e, w), what = w.do;
    let down = 0;
    const lit = () => (what === "group" ? grouping : what === "lfo1" ? page === 1 : what === "lfo2" ? page === 2 : false);
    const draw = () => { show((lit() ? 2 : 0) + down); if (["group", "lfo1", "lfo2"].includes(what)) e.setAttribute("aria-pressed", lit()); };
    e.setAttribute("aria-label", w.dim ? w.n : { lfo1: "LFO 1 page", lfo2: "LFO 2 page", group: "Group: 1 to 8 pick sixteen slots" }[what] ?? what);
    if (w.dim) { e.disabled = true; e.title = "Not on the FM-1"; draw(); return { e, draw }; }
    press(e, (d) => { down = +d; draw(); }, () => {
      if (what === "lfo1" || what === "lfo2") setPage(+what[3]);
      else if (what === "group") { grouping = !grouping; programmer(); }
      else cb.onButton?.(what);
    });
    draw();
    return { e, draw };
  }
  function select(w) {                     // 1 to 16: a slot of the group, or with GROUP lit the group
    const e = box(w, "btn", "button"), show = sprite(e, w), i = w.v - 1;
    let down = 0;
    const draw = () => {
      const all = Math.ceil(patch.slots / 16), on = grouping ? i < all : i + group * 16 < patch.slots;
      show((on ? down : 0) + (i === Math.floor(patch.slot / 16) ? 2 : 0) + (i === patch.slot % 16 ? 4 : 0));
      e.disabled = !on;
      e.setAttribute("aria-label", grouping ? `Group ${i + 1}` : `Slot ${i + 1 + group * 16}`);
    };
    press(e, (d) => { down = +d; draw(); }, () => {
      if (grouping) { group = i; grouping = false; programmer(); }
      else cb.onSelect?.(i + group * 16);
    });
    return { e, draw };
  }
  function label(w) {
    const e = box(w, "pic"), show = sprite(e, w);
    show(0);
    return { e, show };
  }
  function led(w) {
    const e = box(w, "pic"), show = sprite(e, w);
    show(0);
    return { e, show: (on) => show(+on) };
  }
  const readout = (w) => { const e = box(w, w.k, w.k === "number" ? "button" : "div"); if (w.k === "number") e.addEventListener("click", () => cb.onNumber?.()); return { e }; };
  function title(w) { const e = box(w, "title"); el("b", "", e).textContent = "OB-X FM-1"; el("span", "", e).textContent = "OB-Xf on the M-VAVE FM-1"; return { e }; }

  const MAKE = { knob: dial, slider: dial, toggle, multi, list, button, select, label, led, number: readout, name: readout, title };
  // (OB-Xf puts the backgrounds of MASTER and GLOBAL and the pictures behind the controls)
  for (const w of [...layout.widgets].sort((a, b) => (b.k === "label") - (a.k === "label"))) els[w.n] = MAKE[w.k](w);

  // ---- the two LFO pages, the programmer
  function setPage(n) {
    page = n;
    for (const w of layout.widgets) if (w.page) els[w.n].e.style.display = w.page === n ? "" : "none";
    els.lfo1SelectButton.draw();
    els.lfo2SelectButton.draw();
  }
  function programmer() {
    for (const w of layout.widgets) if (w.k === "select" || w.do === "group") els[w.n].draw();
  }
  function setPatch(p) {
    const moved = p.slot !== undefined && p.slot !== patch.slot;
    patch = { ...patch, ...p };
    if (moved) group = Math.floor(patch.slot / 16);
    els.patchNumberMenu.e.replaceChildren();
    el("small", "", els.patchNumberMenu.e).textContent = patch.bank;
    el("span", "", els.patchNumberMenu.e).textContent = String(patch.slot + 1).padStart(3, "0");
    els.patchNumberMenu.e.setAttribute("aria-label", `Bank ${patch.bank} slot ${patch.slot + 1}`);
    const name = els.patchNameLabel.e;
    name.textContent = patch.name;
    for (let px = 18; px >= 12; px--) {      // (32 letters fit, smaller)
      name.style.fontSize = px + "px";
      if (name.scrollWidth <= name.clientWidth) break;
    }
    name.title = patch.name;
    programmer();
  }

  // ---- fitted to the host's width, never stretched
  function fit() {
    scale = Math.min((host.clientWidth || layout.w) / layout.w, 3);
    root.style.transform = `scale(${scale})`;
    frame.style.width = layout.w * scale + "px";
    frame.style.height = layout.h * scale + "px";
  }
  let due = 0;
  new ResizeObserver(() => { cancelAnimationFrame(due); due = requestAnimationFrame(fit); }).observe(host);
  fit();
  P.forEach((p, i) => set(i, p.init));
  setPage(1);
  setPatch({});

  return {
    root, params: P, at: AT, values, set, text, setPage, setPatch,
    setAll(q, device = false) {
      const t = performance.now();
      q.forEach((v, i) => { if (v !== values[i] && !(device && (held === i || t - (touched[i] ?? -1e9) < HOLD_MS))) set(i, v); });
    },
    setVoices(mask) { for (let i = 0; i < layout.voices; i++) els[`voice${i + 1}LED`].show(mask >> i & 1); },
    refresh() { P.forEach((p, i) => set(i, values[i])); },      // (the words' source came: say them again)
  };
}
