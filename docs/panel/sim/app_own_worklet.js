// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// OB-X FM-1's own part of the simulator's worklet (base/web/emu/worklet.js: fm1App): the voices sounding (app/web.c) to the page
// when they change, { type: "app", voices }, looked at 30 times a second.
let last = 0, was = 0;
globalThis.fm1App = {
  process(fm1) {
    if (currentTime - last < 1 / 30) return;
    last = currentTime;
    const m = fm1.ex.web_ox_voices() >>> 0;
    if (m !== was) fm1.port.postMessage({ type: "app", voices: was = m });
  },
};
