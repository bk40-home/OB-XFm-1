/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kris Bishop (bk40-home).
 * A pretend FM-1 for the library page's Sandbox: app/ui/ox_library.c's answers. U1 starts with the starter patches, the other user banks empty; nothing is kept
 * after the page closes. tests/library_test.js holds it and the firmware itself (in fm1-base's simulator) to the same checks. */
(function (G) {
  "use strict";
  const FK = G.FK;
  FK.mockDevice = function () {
    const M = FK.oxf, listeners = new Set(), F = G.FK_DATA.factory.length, NB = F + 8;
    const factory = FK.adapter.factory().map(b => b.slots.filter(Boolean).map(M.pack));
    const banks = Array.from({length: NB}, (_, b) => b < F ? factory[b] : Array.from({length: 128}, (_, s) => b === F && factory[F][s] || null));     /* (U1: the starters) */
    const say = (cmd, d) => setTimeout(() => listeners.forEach(f => f(Uint8Array.from(M.msg(cmd, d)))), 1);
    const dev = {
      pretend: 1,                              /* (its wire is its own: no need to wait for the panel page) */
      busy: 0, played: null,                   /* the tests: BUSY to the next n writes; the last audition */
      send(bytes) {
        const d = Uint8Array.from(bytes), r = M.body(d);
        if (!r) { if (d[1] === 0x7D && d[2] === 0x4F && d[3] === 0x58 && d[4] >= M.WHO && d[4] <= M.PLAY) say(M.ACK, [d[4], 0, 0, 1]); return; }
        const [cmd, b = 0, s = 0] = r, ack = what => say(M.ACK, [cmd, b, s, what]);
        if (cmd === M.WHO) say(M.IS, [...Array.from("OB-X FM-1\0sandbox\0", c => c.charCodeAt(0)), NB, 12]);
        else if (cmd === M.READ) {
          if (b >= NB || s >= banks[b].length) { ack(2); return; }
          for (const x of banks[b].slice(s, r[3] ? s + r[3] : 128).entries()) say(M.SLOT, [b, s + x[0], ...(x[1] ? M.pack7(x[1]) : [])]);
        } else if (cmd === M.WRITE || cmd === M.EMPTY) {
          const rec = cmd === M.WRITE ? M.unpack7(r.slice(3)) : null;
          if (rec && (r.length !== 3 + M.REC7 || !M.unpack(rec))) ack(1);
          else if (b < F || b >= NB) ack(2);
          else if (dev.busy > 0) { dev.busy--; ack(3); }
          else { banks[b][s] = rec; ack(0); }
        } else if (cmd === M.PLAY) { dev.played = M.unpack(M.unpack7(r.slice(1))); say(M.ACK, [cmd, 0, 0, dev.played ? 0 : 1]); }
      },
      listen(f) { listeners.add(f); return () => listeners.delete(f); },
      close() { listeners.clear(); },
    };
    return dev;
  };
})(typeof window !== "undefined" ? window : globalThis);
