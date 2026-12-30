# Licensing

OB-X FM-1 as a whole is **GPL-3.0-only** (`LICENSE`).

| Part | Licence | From |
| --- | --- | --- |
| `app/dsp/ox_osc.*`, `app/dsp/ox_filter.*`, `app/dsp/gen/ox_blep.h`, `tools/compare/cmp_dsp.cpp` | GPL-3.0-or-later | [OB-Xf](https://github.com/surge-synthesizer/OB-Xf) (Surge Synth Team), after OB-Xd by Vadim Filatov; Copyright 2013-2025 by its authors. Rewritten in C for the FM-1 |
| The OB-Xd conversion in `library/adapter-obxfm1.js` (`fromXd`), `tools/compare/dump_obxd.cpp` | GPL-3.0-or-later | OB-Xf's `src/state/ObxdImporter.cpp`; Copyright 2013-2025 by its authors. Rewritten in JavaScript |
| `docs/panel/art/*.svg`, `docs/panel/layout.json` | GPL-3.0-or-later | OB-Xf's VectorTheme, copied by `tools/gen_panel.py`: `docs/panel/art/README.md` says what is changed |
| `docs/panel/panel.js` | GPL-3.0-or-later | How the controls are drawn: after OB-Xf's `src/gui` and `src/ObxfEditor.cpp`; the module after M-Vsynth2's `sim/oxo/panel.js` |
| `docs/panel/library.js`, and Edit / Keep in `library/adapter-obxfm1.js` | GPL-3.0-only | After M-Vsynth2's `library/adapter-mvsynth2.js` and `sim/sim.js`; Copyright (C) 2026 Kris Bishop |
| `docs/panel/sim/app.wasm` | GPL-3.0-only | This firmware with fm1-base's simulator (MPL-2.0), built by `tools/build_sim.sh`; wasi-libc, from Zig, is in it (Apache-2.0 with LLVM exceptions or MIT; parts from musl, MIT) |
| `docs/panel/sim/*.js`, `docs/panel/sim/parts/*.js` but `app_own_worklet.js` | MPL-2.0 | [fm1-base](https://github.com/tidelands/fm1-base)'s `web/`, Copyright (C) 2026 Charles Vestal, Henri David; unchanged |
| `docs/panel/art/Jersey20.ttf` | OFL-1.1 | [Soft Type Jersey](https://github.com/scfried/soft-type-jersey), Copyright 2023 The Soft Type Project Authors |
| The 620 factory patches: `app/patch/gen/ox_factory.*`, and in the firmware, `app.wasm` and `docs/library.html` | CC0 or public domain, as each file says | OB-Xf's `assets/installer/Surge Synth Team/OB-Xf/Patches`; authors and licences one by one: `app/patch/gen/ox_factory.tsv`. The one without a licence is left out |
| The 68 starter patches in U1: `tools/patch/starters.tsv`, `app/patch/gen/ox_starter.*`, and in the firmware, `app.wasm` and `docs/library.html` | 17: their authors', shared freely for OB-Xd, credited here. 51: Copyright (C) 2026 Kris Bishop, GPL-3.0-only for his part | 10 by ThePresent (ThP Synth Presets), 7 by Ingo Weidner (Ingonator), from the banks that came with OB-Xd 2 (discoDSP), converted. 51 by Kris Bishop: 48 reworked from patches in those banks by J3PO (Julian Waterfall Pollack), Kujashi (Schiffbauer), Luke's Soundhouse (Lukas Lundh) and Breeze, 2 from OB-Xf factory patches (CC0 / public domain) by Saif Sameer and Black Sided Sun, 1 new. Patch by patch: `docs/PATCHES.md`. An author who wants something out: open an issue, and it goes |
| `docs/library.html` | GPL-3.0-only | Built from `library/` and [fm1-kit](https://github.com/bk40-home/fm1-kit) (GPL-3.0-only) |
| `app/seq/mv_*` but `mv_arp.*` | GPL-3.0-only | The sequencer and metronome of [JT-80x0](https://github.com/bk40-home/M-vance) (`firmware/src`, `15f8788`), unchanged; Copyright (C) 2026 Kris Bishop |
| `app/seq/mv_arp.*` | GPL-3.0-only | JT-80x0's arpeggiator (as above, unchanged), ported from [Skiff](https://github.com/illuminus5/skiff) (`firmware/src/seq.c`), a fork of Felucca: Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (Felucca); illuminus5 (Skiff's changes) |
| `app/fx/mv_*` | GPL-3.0-only | The chorus, delay and plate of [JT-80x0](https://github.com/bk40-home/M-vance) (`firmware/src`, `15f8788`), Copyright (C) 2026 Kris Bishop, ported from his JT-8000 (Jteensy8000); the plate after hexefx's by Piotr Zapart, a Dattorro tank: MIT, its notice in `docs/licences/hexefx-MIT.txt` |
| `ox_exp2f` in `app/dsp/ox_math.h` | MPL-2.0 | [fm1-base](https://github.com/tidelands/fm1-base)'s `include/fastmath.h`, Copyright (C) 2026 Charles Vestal |
| `docs/licences/*.txt` | their own | The GPL's and the MPL's texts, and the plate reverb's MIT notice, for the web pages and the releases |
| The rest of `app/`, `docs/`, `library/`, `tools/`, `tests/`, the scripts | GPL-3.0-only | Copyright (C) 2026 Kris Bishop (bk40-home) |
| `base/` (a submodule) | MPL-2.0, file by file; its own `LICENSING.md` has the exceptions | fm1-base, on [felucca-bsp](https://github.com/hugelton/felucca-bsp) |

A firmware package (`.fwsc`) has the above and, from fm1-base's own Bluetooth stack and felucca-bsp, the radio's tables and calibration under
Apache-2.0 (`base/bsp/NOTICE`). So a release goes out with `LICENSE`, this file, `base/LICENSE` (MPL-2.0), the texts in `base/LICENSES`,
`base/NOTICE`, `base/bsp/NOTICE`, `docs/licences/hexefx-MIT.txt` and a link to its source: one file, `obxfm1-X.Y-licences.txt` (`tools/licences.sh`).

None of JieLi's binary radio libraries may be linked: a GPL firmware can't ship them. Bluetooth uses fm1-base's own
stack (`ble_stack = "own"`).

"Oberheim" and "OB-X" are trademarks of their owners. This project is not affiliated with Oberheim, discoDSP or the
Surge Synth Team.
