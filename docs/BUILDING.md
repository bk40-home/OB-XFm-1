# Building, releasing, and where things are

[Back to the front page](../README.md)

## Build and flash

`.\flash.ps1` on Windows opens a menu, as JT-80x0's: 1 (Enter) tests if anything changed, builds in WSL and installs; T all tests; F no tests;
2 no install; 3 / 4 the panel's simulator (and serve); 5 everything; 6 the factory banks rebuilt from OB-Xf first; 7 serve only; I install again.
Switches skip the menu (`Get-Help .\flash.ps1 -Detailed`). Or in WSL / Linux: `sh build.sh`, giving `app/build/obxfm1.fwsc`.
It needs the AC79 SDK where M-Vsynth2 has it, and fetches its compiler once:
[pi32v2-llvm](https://github.com/tidelands/pi32v2-llvm), open source, into `~/.pi32v2-llvm`. `.\flash.ps1 -Jieli` (`FM1B_TOOLCHAIN=jieli sh build.sh`)
builds the same with JieLi's compiler, to compare.

`.\cpu.ps1` reads the CPU figures over USB: it runs the CPU page's test with Bluetooth off, on, and with a phone connected, prints a
table beside the build before's and keeps it in `build/cpu`. `-Linked`: what the web panel's link costs (close the panel's page first).
`-Now`: one line. `-Listen`: it stays on and takes readings asked for
through `build/cpu/ask.txt` (`tools/cpu.py` lists the few words it knows). Once: `py -m pip install mido python-rtmidi`.

## Making a release

1. `.\flash.ps1`, menu T: every test, built, played.
2. If the screens changed: `sh tools/site_pictures.sh`. If `run_tests.sh` says that `docs/words` lacks this build's words, copy them as it says.
3. Something players should be told? Add it at the end of `NEWS` in `app/ui/ox_news.c`: an FM-1 that is updated shows it once, a new one never.
   Never take an entry out or change their order.
4. Commit, push, then push a tag `vX.Y` (`v1.0`; `v1.0-rc1` is a pre-release).

`.github/workflows/release.yml` builds that commit on GitHub, runs the tests, signs the packages (the Firmware Hub's "Built from source") and publishes
them: `obxfm1-X.Y.fwsc`, `obxfm1-X.Y.rfm1` for host apps such as RemoteFM1, the licences, `firmware.json`, `SHA256SUMS`. Then `pages.yml` puts up the
site with that release's installer; it runs again on each push to `main`. Once: the repository public, and Settings > Pages > Source: GitHub Actions.
Here: `sh build.sh --release X.Y`, then `sh tools/build_site.sh app/build/obxfm1-X.Y.fwsc X.Y build/site`.

## Layout

```
app/          the firmware: app.c, fm1.toml (build settings)
app/dsp/      the sound, no FM-1 code, builds anywhere: ox_osc, ox_filter, ox_env, ox_lfo (each on its own), ox_sound (a patch
              in the engine's units), ox_voice, ox_alloc (which voices a key gets), ox_synth (12 voices), ox_limit
app/seq/      the sequencer and metronome: JT-80x0's (mv_*: M-vance's files), behind ox_seq
assets/       the README's logo and pictures
app/site/     the site's front page and the pictures of the screen (tools/site_pictures.sh)
app/fx/       the effects: JT-80x0's chorus, delay and plate (mv_*: M-vance's files), behind ox_fx
app/patch/    OB-Xf's parameters, the patch record, the factory banks, the user banks in flash (docs/PATCHES.md)
app/ui/       the pages (ox_pages: no FM-1 code), the screens, the settings, the panel; ox_library and ox_link: the web pages' messages
app/web.c     what the browser's simulator has besides; app/web/emu: its worklet's part
docs/panel/   the web panel: panel.js draws layout.json with OB-Xf's art, link.js the live link, device.js the FM-1 on USB, follow.js the simulator kept the same as it,
              settings.js the FM-1 tab and SAVE, library.js the library page's Edit and Keep and the wire they share, sim.js and sim/ the firmware in the
              browser, fm1.js the small FM-1
library/      the library page's adapter (files, transfers) and its pretend FM-1; docs/library.html is built from them and fm1-kit
docs/licences/ what the web pages are made of, and the licences' texts
base/         fm1-base, a submodule (its own submodule: felucca-bsp)
tools/        gen_blep.py (tables from OB-Xf), gen_knob.py (the knob's picture), cpu.py (the CPU figures over USB), gen_library_page.py, gen_panel.py (the web panel from OB-Xf's theme), build_sim.sh (its simulator), build_site.sh, site_pictures.sh, licences.sh (the site, its pictures, a release's licences), serve.py, patch/ (.fxp files), compare/ (our sound beside OB-Xf's own code)
tests/        run_tests.sh: the patch record, the user banks with the power cut, the pages, the synth on its own, the simulator, the library page and the web panel's link against it, the two pages together
```
