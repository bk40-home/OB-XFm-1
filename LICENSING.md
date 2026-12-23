# Licensing

OB-X FM-1 as a whole is **GPL-3.0-only** (`LICENSE`).

| Part | Licence | From |
| --- | --- | --- |
| `app/dsp/ox_osc.*`, `app/dsp/ox_filter.*`, `app/dsp/gen/ox_blep.h`, `tools/compare/cmp_dsp.cpp` | GPL-3.0-or-later | [OB-Xf](https://github.com/surge-synthesizer/OB-Xf) (Surge Synth Team), after OB-Xd by Vadim Filatov; Copyright 2013-2025 by its authors. Rewritten in C for the FM-1 |
| The OB-Xd conversion in `library/adapter-obxfm1.js` (`fromXd`), `tools/compare/dump_obxd.cpp` | GPL-3.0-or-later | OB-Xf's `src/state/ObxdImporter.cpp`; Copyright 2013-2025 by its authors. Rewritten in JavaScript |
| `docs/panel/art/*.svg`, `docs/panel/layout.json` | GPL-3.0-or-later | OB-Xf's VectorTheme, copied by `tools/gen_panel.py`: `docs/panel/art/README.md` says what is changed |
| `docs/panel/panel.js` | GPL-3.0-or-later | How the controls are drawn: after OB-Xf's `src/gui` and `src/ObxfEditor.cpp`; the module after M-Vsynth2's `sim/oxo/panel.js` |
| `docs/panel/sim/app.wasm` | GPL-3.0-only | This firmware with fm1-base's simulator (MPL-2.0), built by `tools/build_sim.sh` |
| `docs/panel/sim/*.js`, `docs/panel/sim/parts/*.js` but `app_own_worklet.js` | MPL-2.0 | [fm1-base](https://github.com/charlesvestal/fm1-base)'s `web/`, Copyright (C) 2026 Charles Vestal, Henri David; unchanged |
| `docs/panel/art/Jersey20.ttf` | OFL-1.1 | [Soft Type Jersey](https://github.com/scfried/soft-type-jersey), Copyright 2023 The Soft Type Project Authors |
| `docs/library.html` | GPL-3.0-only | Built from `library/` and [fm1-kit](https://github.com/bk40-home/fm1-kit) (GPL-3.0-only) |
| `ox_exp2f` in `app/dsp/ox_math.h` | MPL-2.0 | [fm1-base](https://github.com/charlesvestal/fm1-base)'s `include/fastmath.h`, Copyright (C) 2026 Charles Vestal |
| The rest of `app/`, `library/`, `tools/`, `tests/`, the scripts | GPL-3.0-only | Copyright (C) 2026 Kris Bishop (bk40-home) |
| `base/` (a submodule) | MPL-2.0, file by file; its own `LICENSING.md` has the exceptions | fm1-base, on [felucca-bsp](https://github.com/hugelton/felucca-bsp) |

None of JieLi's binary radio libraries may be linked: a GPL firmware can't ship them. Bluetooth uses fm1-base's own
stack (`ble_stack = "own"`).

"Oberheim" and "OB-X" are trademarks of their owners. This project is not affiliated with Oberheim, discoDSP or the
Surge Synth Team.
