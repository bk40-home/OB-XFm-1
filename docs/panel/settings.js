// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// What the FM-1 has and OB-Xf's panel has no place for: the FM-1 tab (star, tempo, UNI MAX, HOME's knobs) and the SAVE dialog.
//
//   const tab = createSettings(host, params, { onSet(id, value) })     tab.show(link)   link.js's, as it is now
//   const save = createSave(params)     await save(link, where)        where: "the FM-1", "this browser". -> "U3 005", or null
import { ID, NONE, FACTORY_BANKS, bankName } from "./link.js";

const UNI = ["Off", "2", "3", "4", "6"], TEMPO = [30, 300], USER_BANKS = 8, SLOTS = 128, NAME = 32;      // (app/ui/ox_state.c)
const USUAL = ["FilterCutoff", "FilterResonance", "FilterEnvAmount", "AmpEnvRelease"];                    // (knob_id's)
const el = (tag, attrs = {}, ...kids) => { const e = document.createElement(tag); Object.assign(e, attrs); e.append(...kids); return e; };
const no3 = (slot) => String(slot + 1).padStart(3, "0");

export function createSettings(host, params, { onSet }) {
  const field = (text, e, hint) => el("label", { className: "field" }, el("span", {}, text), e, ...(hint ? [el("small", {}, hint)] : []));
  const star = el("button", { type: "button", className: "star" });
  star.addEventListener("click", () => onSet(ID.STAR, star.getAttribute("aria-pressed") === "true" ? 0 : 1));
  const tempo = el("input", { type: "number", min: TEMPO[0], max: TEMPO[1], step: 1 });
  tempo.addEventListener("change", () => {
    const v = Math.max(TEMPO[0], Math.min(TEMPO[1], Math.round(+tempo.value)));
    if (tempo.value !== "" && Number.isFinite(v)) onSet(ID.TEMPO, tempo.value = v);
  });
  const uni = el("select", {}, ...UNI.map((w, i) => new Option(w, i)));
  uni.addEventListener("change", () => onSet(ID.UNI, +uni.value));
  const byName = params.map((p, i) => [p.name, i]).filter(([, i]) => params[i].key !== "HQMode").sort((a, b) => a[0].localeCompare(b[0]));
  const home = USUAL.map((usual, k) => {
    const s = el("select", {}, new Option(`As usual: ${params.find((p) => p.key === usual).name}`, NONE), ...byName.map(([n, i]) => new Option(n, i)));
    s.addEventListener("change", () => onSet(ID.HOME + k, +s.value));
    return s;
  });
  const patchOf = el("legend"), all = el("div", { className: "fields" },
    el("fieldset", {}, patchOf, field("Star", star, "SEQ lists the starred ones as Favourites"),
      ...home.map((s, k) => field(`HOME knob ${k + 1}`, s))),
    el("fieldset", {}, el("legend", {}, "For every patch"), field("Tempo, BPM", tempo, "For LFOs in sync. A MIDI clock comes before it"),
      field("UNI MAX", uni, "At most this many voices a key in unison")));
  host.append(all);
  return {
    show(link) {
      const s = link.state;
      for (const f of all.children) f.disabled = !s;
      patchOf.textContent = s ? `This patch: ${s.name}` : "This patch";
      star.setAttribute("aria-pressed", !!s?.star);
      star.textContent = s?.star ? "★ Starred" : "☆ Not starred";
      if (!s) return;
      if (document.activeElement !== tempo) tempo.value = s.tempo;
      uni.value = s.uni;
      home.forEach((e, k) => { e.value = params[s.home[k]] ? s.home[k] : NONE; });
    },
  };
}

export function createSave(params) {
  const bank = el("select", {}, ...Array.from({ length: USER_BANKS }, (_, i) => new Option("U" + (i + 1), FACTORY_BANKS + i)));
  const slot = el("select"), name = el("input", { type: "text", maxLength: NAME, spellcheck: false, autocomplete: "off" });
  const go = el("button", { type: "submit", className: "main" }, "Save"), cancel = el("button", { type: "button" }, "Cancel");
  const head = el("h2"), say = el("p", { className: "say" });
  say.setAttribute("role", "status");
  const form = el("form", {}, head, el("label", {}, "Name", name), el("label", {}, "Bank", bank), el("label", {}, "Slot", slot), say,
                  el("div", { className: "row" }, go, cancel));
  const dlg = el("dialog", { className: "ask" }, form);
  document.body.append(dlg);
  const WAITS = "The library page is using the FM-1: waiting for it…";
  let link = null, done = null, names = [], saving = false, stop = false, turn = 0;

  const what = () => { if (!saving) say.textContent = names[+slot.value] ? `Replaces “${names[+slot.value]}”` : ""; };
  async function list(want) {             // the bank's slots by name; want: the slot to be on, null the first empty one
    const mine = ++turn, b = +bank.value;
    names = [];
    const fill = (f) => slot.replaceChildren(...Array.from({ length: SLOTS }, (_, i) => new Option(no3(i) + f(i), i)));
    fill(() => "");
    slot.value = want ?? 0;
    say.textContent = "Reading the bank…";
    try {
      const got = await link.names(b, SLOTS, { onWait: () => { if (mine === turn) say.textContent = WAITS; } });
      if (mine !== turn) return;
      names = got;
      const at = want ?? Math.max(0, got.indexOf(null)), now = slot.value;
      fill((i) => (got[i] === null ? "  (empty)" : "  " + got[i]));
      slot.value = now !== String(want ?? 0) ? now : at;                      // (chosen meanwhile: that)
      what();
    } catch (e) { if (mine === turn) say.textContent = `The names in the bank could not be read: ${e.message}`; }
  }
  bank.addEventListener("change", () => list(null));
  slot.addEventListener("change", what);
  cancel.addEventListener("click", () => { if (saving) stop = true; else dlg.close(); });
  dlg.addEventListener("cancel", (e) => { if (saving) { e.preventDefault(); stop = true; } });
  dlg.addEventListener("close", () => { turn++; done?.(null); done = null; });
  form.addEventListener("submit", async (e) => {
    e.preventDefault();
    if (saving) return;
    const s = link.state;
    if (!s) { say.textContent = "No answer: try again"; return; }
    const b = +bank.value, n = +slot.value, own = b === s.bank && n === s.slot;
    const text = [...name.value].map((c) => (c >= " " && c <= "~" ? c : "?")).join("").trim() || "Untitled";
    saving = true;
    stop = false;
    turn++;                                // (a bank still being read: no longer listened to)
    go.disabled = bank.disabled = slot.disabled = name.disabled = true;
    say.textContent = "Saving…";
    try {
      await link.save(b, n, { ...link.sound, name: text, star: own && s.star },       // (a copy is not a favourite yet, as on the FM-1)
        { onBusy: () => { say.textContent = "It is still sounding: lift the keys, and it saves"; }, onWait: () => { say.textContent = WAITS; }, cancelled: () => stop });
      done?.(`${bankName(b)} ${no3(n)}`);
      done = null;
      dlg.close();
    } catch (err) { say.textContent = stop ? "Not saved" : `Not saved: ${err.message}`; }
    saving = go.disabled = bank.disabled = slot.disabled = name.disabled = false;
  });

  return (to, where) => new Promise((ok) => {
    const s = to.state, user = s.bank >= FACTORY_BANKS;
    done?.(null);
    link = to;
    done = ok;
    head.textContent = `Save to ${where}`;
    name.value = s.name;
    bank.value = user ? s.bank : FACTORY_BANKS;
    dlg.showModal();
    go.focus();
    list(user ? s.slot : null);
  });
}
