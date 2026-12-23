// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The firmware in the browser: sim/ is fm1-base's emulator as tools/build_sim.sh leaves it (app.wasm in its AudioWorklet, its parts:
// resample, midi, data). Its page is not used: this starts the worklet and passes on what goes in and comes out.
//
//   const words = await loadWords()              words(id, q, sync): a value as the FM-1's screen has it; no sound needed
//   const sim = await startSim({ onSysex(bytes), onMidi(bytes), onVoices(mask), onFrame(frame), status(text), master })
//   sim.midi(bytes)  sim.input(message)          midi: SysEx too; input: worklet.js's "keys", "buttons", "enc", "master"
//   sim.mute(on)                                 not heard, but it plays on: its scope and voices go on moving
//   onMidi                                       what its keys send: notes
//   sim.ac                                       the AudioContext
const BASE = new URL("sim/", import.meta.url), STORE = "obxfm1-emu-store";     // (the name fm1-base's own page and its data part use)

let bytes = null;
const wasm = () => (bytes ??= fetch(new URL("app.wasm", BASE)).then((r) => {
  if (!r.ok) throw new Error("the simulator is missing (docs/panel/sim: sh tools/build_sim.sh)");
  return r.arrayBuffer();
}).catch((e) => { bytes = null; throw e; }));

export async function loadWords() {
  const none = new Proxy({}, { get: () => () => 0 });
  const { instance } = await WebAssembly.instantiate(await wasm(), { wasi_snapshot_preview1: none, env: none });
  const ex = instance.exports;
  ex._initialize?.();
  return (id, q, sync = 0) => {
    const at = ex.web_ox_text(id, q, sync), m = new Uint8Array(ex.memory.buffer, at, 16);
    return String.fromCharCode(...m.subarray(0, m.indexOf(0)));
  };
}

// the settings and the map of the banks (the banks themselves: the data part, in IndexedDB)
function stored() {
  try {
    return Object.fromEntries(Object.entries(JSON.parse(localStorage.getItem(STORE) || "{}"))
      .map(([o, s]) => [o, Uint8Array.from(atob(s), (c) => c.charCodeAt(0)).buffer]));
  } catch { return {}; }
}
function store(objects) {
  try {
    localStorage.setItem(STORE, JSON.stringify(Object.fromEntries(Object.entries(objects).map(([o, b]) => [o, btoa(String.fromCharCode(...b))]))));
  } catch { /* a private window: this visit only */ }
}

export async function startSim({ onSysex, onMidi, onVoices, onFrame, status, master }) {
  const ac = new AudioContext({ sampleRate: 44100, latencyHint: "interactive" });
  try {
    ac.resume();                                   // (while the click still counts)
    const at = (f) => new URL(f, BASE).href;
    const [bin, app, midi] = await Promise.all([wasm(), import(at("app.js")), import(at("parts/midi.js")),
      ac.audioWorklet.addModule(at("app_worklet.js")).then(() => ac.audioWorklet.addModule(at("worklet.js")))]);
    const node = new AudioWorkletNode(ac, "fm1", { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2] });
    const gain = new GainNode(ac);
    node.connect(gain).connect(ac.destination);
    await new Promise((ready, failed) => {
      node.onprocessorerror = () => failed(new Error("the simulator stopped"));
      node.port.onmessage = ({ data: m }) => {
        if (m.type === "ready") ready();
        else if (m.type === "frame") { if (m.store) store(m.store); onFrame(m); }
        else if (m.type === "app" && m.voices !== undefined) onVoices(m.voices);
        else if (m.type === "app") app.message(m);
      };
      midi.fromDevice((m) => { if (m[0] === 0xf0) onSysex(m); else onMidi(m); });
      app.attach({ node, ac, status });
      node.port.postMessage({ type: "load", wasm: bin.slice(0), store: stored(), master });
    });
    return { ac, midi: (b) => midi.toDevice(b), input: (m) => node.port.postMessage(m),
             mute: (on) => gain.gain.setTargetAtTime(on ? 0 : 1, ac.currentTime, 0.005) };
  } catch (e) { ac.close(); throw e; }
}
