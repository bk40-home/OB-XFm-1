# OB-X FM-1

[OB-Xf](https://github.com/surge-synthesizer/OB-Xf), the Surge Synth Team's open-source polysynth, on the M-VAVE FM-1.
Built on [fm1-base](https://github.com/charlesvestal/fm1-base). GPL-3.0-only (`LICENSING.md`).

**[Install](https://bk40-home.github.io/OB-XFm-1/install/)** from Chrome or Edge, or see [the site](https://bk40-home.github.io/OB-XFm-1/). The 620 factory patches with all of OB-Xf's voice (12 voices at most, on two cores), every parameter
on the panel, eight banks of your own, chorus, delay and reverb, a sequencer and an arpeggiator, Bluetooth MIDI, and two web pages: a patch library, and OB-Xf's panel, which plays the firmware in the browser or,
linked, the FM-1 itself. The plan: `docs/design/plan.md`.

> **Before the first install:** it keeps its banks and settings in the part of the flash that M-Vsynth2, JT-80x0 and
> other firmwares use for theirs. Back up their banks first.

## Build and flash

`.\flash.ps1` on Windows (tests, WSL build, install). Or in WSL / Linux: `sh build.sh`, giving `app/build/obxfm1.fwsc`.
It needs the JieLi toolchain and AC79 SDK where M-Vsynth2 has them.

`.\cpu.ps1` reads the CPU figures over USB: it runs the CPU page's test with Bluetooth off, on, and with a phone connected, prints a
table beside the build before's and keeps it in `build/cpu`. `-Linked`: what the web panel's link costs (close the panel's page first).
`-Now`: one line. `-Listen`: it stays on and takes readings asked for
through `build/cpu/ask.txt` (`tools/cpu.py` lists the few words it knows). Once: `py -m pip install mido python-rtmidi`.

## Making a release

1. `.\flash.ps1`: tested, built, played.
2. If the screens changed: `sh tools/site_pictures.sh`. If `run_tests.sh` says that `docs/words` lacks this build's words, copy them as it says.
3. Commit, push, then push a tag `vX.Y` (`v1.0`; `v1.0-rc1` is a pre-release).

`.github/workflows/release.yml` builds that commit on GitHub, runs the tests, signs the packages (the Firmware Hub's "Built from source") and publishes
them: `obxfm1-X.Y.fwsc`, `obxfm1-X.Y.rfm1` for host apps such as RemoteFM1, the licences, `firmware.json`, `SHA256SUMS`. Then `pages.yml` puts up the
site with that release's installer; it runs again on each push to `main`. Once: the repository public, and Settings > Pages > Source: GitHub Actions.
Here: `sh build.sh --release X.Y`, then `sh tools/build_site.sh app/build/obxfm1-X.Y.fwsc X.Y build/site`.

## Playing it

| | |
| --- | --- |
| Keys | play, with velocity; OCT- / OCT+ the octave, both together: all notes off |
| PRESET | the next patch of the list, on every page; the list shows for 2 seconds. Empty slots are passed over |
| HOME | the patch, a scope, four knobs: cutoff, resonance, filter envelope, amp release, or the patch's own choice (GLO, HOME KNOBS). HOME again, or while the list shows: the patch list stays open; once more closes it |
| The patch list | PRESET or SELECT: the patch, which plays. KNOB 1 SOURCE: ALL (the five factory banks F1 .. F5, then yours), FAVS, U1 .. U8. KNOB 2 CATEGORY, with ALL: one of OB-Xf's 19, the factory's patches in it. KNOB 3 STAR: right stars, left unstars. KNOB 4 BACK: left, the sound from before you went through the list, unsaved edits and all; right, the new one again. An empty slot is OB-Xf's Init patch. PRESET stays in the source and category chosen, also after a power cycle; a program change to, or a save in, a place that is not in the list sets it to ALL |
| ALGORITHM | every page in turn |
| LFO, EDIT, ENV, SEL, FX, GLO, SEQ | a section (ARP's: held): the page it showed last; again: its next one |
| KNOB 1 .. 4 | the page's four; turned fast they go further. SELECT: the knob touched last, by its smallest step (a cent, 0.025 %) |
| SAVE | KNOB 1 the bank, KNOB 2 the slot (it says what it replaces), KNOB 3 the cursor in the name, KNOB 4 or SELECT the character. SAVE again writes; any other button leaves |
| FX | the effects, for every patch the same: chorus, delay and plate reverb |
| SEQ | the sequencer: LENGTH, QUANT, TRANSPOSE and its ROOT; again: the metronome |
| PLAY | starts the sequencer from bar 1, and stops it, on every page |
| REC | records the keys on top of what is there; from stopped, after a bar's count. Again: only plays. Held for a second: CLEAR, once REC is pressed again |
| ARP | a tap: the arpeggiator on (lit) and off, on every page. Held for half a second: its pages; held again: the next |

| Section | Pages |
| --- | --- |
| LFO | LFO 1 and LFO 2 (rate and amounts, wave, what amount 1 and amount 2 go to), VIBRATO |
| EDIT | OSC 1, OSC 2, OSC 2 TO 1 (detune, sync, cross-mod), ENV TO PITCH, ENV TO PW, MIXER, TONE |
| ENV | FILTER ENV, AMP ENV, each with a second page (curve, velocity) |
| SEL | FILTER, FILTER TYPE, XPANDER |
| FX | EFFECTS (all on or off, the three levels), CHORUS (12 types: chorus, flanger, phaser; SYNC), DELAY (panned or mono, to 900 ms), DELAY SYNC, REVERB (size, damping), REVERB TONE (FREEZE too) |
| GLO | VOICE, UNISON, PITCH BEND, MASTER, VARIATION, PAN 1-4, PAN 5-8; HOME KNOBS; GLOBAL 1 (tempo, clock, MIDI channel, UNI MAX), GLOBAL 2 (theme, Bluetooth, velocity curve), CPU |

- Values read as in the plugin. A knob drawn dim does nothing as the patch's other switches are.
- **Effects** are not saved in a patch: they stay as set when the patch changes, and over a power-off. One at level 0 costs nothing.
- **The sequencer** has one track of up to 32 bars and 256 notes, **kept until power-off**. TRANSPOSE: while it plays and does not record,
  a key moves the line from its next note instead of sounding; ROOT's note in the octave from C4 plays it as recorded. It follows a MIDI START, STOP
  and clock with CLOCK on AUTO. Settings are not written to the flash while it runs.
- **The arpeggiator** has the keys while it is on, the panel's and MIDI's, for every patch the same: MODE (14: up, down, both, random, as played,
  chord ..), RATE, OCTAVE (1 .. 4), GATE; HOLD (it plays on with the keys up; the next chord takes over), SWING, CHANCE (how often a step plays),
  ORDER (by pitch, or as played). Its notes have one velocity. REC records the keys, not the arpeggio; TRANSPOSE has them first; the sequencer's
  own notes do not go through it. Its step 1 falls on bar 1 when the sequencer starts. Kept over a power-off, on or off too. All notes off ends HOLD.
- **Tempo** is for the sequencer, the arpeggiator, and for LFOs, delay and chorus in SYNC. CLOCK AUTO follows a MIDI clock while there is one and keeps its tempo when it stops; INT does not.
- **UNI MAX** trims voices a key in unison: many patches take 4 or 8, which leaves few keys.
- A save into a slot that holds a patch rewrites its bank: the sound stops for a moment. Settings save themselves once nothing has
  sounded for a few seconds.
- MIDI in, over USB, TRS and Bluetooth: notes, sustain, pitch wheel, mod wheel (vibrato), clock, program change with bank select
  (CC 0: 0 .. 4 the factory banks, 5 .. 12 yours).
- **CPU** (GLO's last page): the render in % of a block, average and peak since the page opened. TEST plays the dearest voice there
  is on 12 held notes, + LFOS with both LFOs on everything, + FX with every effect as well; leaving the page brings your patch back.

## The patch library

Open `docs/library.html` in Chrome or Edge, plug the FM-1 in, **Connect** and allow MIDI. One file, nothing to install; it works offline
and sends nothing anywhere. Without an FM-1: **Sandbox**.

- **Open files / Folder** takes OB-Xf's `.fxp`, OB-Xd's `.fxp` and `.fxb`, and zips of them. An OB-Xd patch is converted as OB-Xf
  itself converts it. The 620 factory patches are built in.
- Drag patches from above into U1 .. U8, then **Send**: only what changed is written, and each slot is read back and compared.
  Double-click plays a patch on the FM-1 without saving it.
- **Save...** gives a bank as a zip of `.fxp` files that OB-Xf opens. Save your banks before trying another firmware.
- Lift the keys to Send: it waits while something sounds. If the cable or the power goes before the read-back, the bank being written
  stays as it was.
- What the FM-1 has no room for stays in the file and is said in the details: HQ, more than 12 voices, the velocity / pressure matrix.
- **Edit ▸** (in **Patch details**, or `I`) plays the patch on the panel below. **Keep in library** there brings it back into the slot it came
  from: in U1 .. U8 a change like any other, to Send or undo (Ctrl+Z). What the FM-1 has no room for (author, licence, matrix) stays with
  it. A built-in patch can't be changed: drag it into a bank of your own first, or SAVE it from the panel. Edit needs the page served
  (`.\flash.ps1 -Serve`), not opened from disk.
- The library and the panel may both be connected: one waits while the other reads or writes (not a library opened from disk). `cpu.ps1`
  can't use the FM-1 while either page has it (Windows gives a MIDI port to one program).

After a change to `library/`, the parameters or the factory banks: `python3 tools/gen_library_page.py` (it needs
[fm1-kit](https://github.com/bk40-home/fm1-kit) beside this repo).

## The panel

`.\flash.ps1 -Serve` (or `python3 tools/serve.py`) opens `http://localhost:8002/panel/` in Chrome or Edge: OB-Xf's panel playing this
firmware, which runs in the page. Click, then play with the keys below or the computer's (Z to M, Q to O), or a MIDI keyboard (**MIDI ports**).

- Drag up and down; Shift is fine, Ctrl whole steps, double-click the default. Values read as on the FM-1. Dimmed controls are OB-Xf's
  that the FM-1 does not have.
- The small FM-1 below is the whole firmware: what is turned there moves the panel, and the other way round.
- PREV / NEXT the patches, 1 to 16 (with GROUP) the bank's slots, UNDO the patch as it is in its slot, INIT OB-Xf's Init. SAVE asks for
  a name and one of your slots. BROWSE opens the patch list on the small FM-1. MENU changes between the two tabs under the panel.
- The **FM-1** tab has what OB-Xf's panel has no place for: the star, HOME's four knobs, tempo, UNI MAX.
- A patch from the library's **Edit** plays here; **Keep in library** shows as long as it is that patch, edited or saved. UNDO goes back
  to it as the library has it. Load another patch and the button goes.
- Banks and settings stay in this browser; **Factory reset** forgets them.

**Link FM-1**, with the FM-1 on USB: the panel and the FM-1 follow each other.

- **The sound is the FM-1's.** The simulator runs along with it, muted, so the screen, the scope, the lights and the voice LEDs on the page
  move with what is played, on the page or on the FM-1's own keys. They are the simulator's drawing, not a picture of the FM-1's audio.
- If you have changed the sound on the page, it asks: **keep the page's sound or the FM-1's?** Otherwise the FM-1's is taken.
- SAVE writes to the FM-1 and reads the slot back. While something sounds it waits; lift the keys.
- A keyboard chosen under **MIDI ports** plays the FM-1 too. Notes that reach the FM-1 by Bluetooth or its TRS input sound, but do not
  show on the page. Theme, Bluetooth, clock, velocity curve and MIDI channel are not linked: set them on the FM-1.
- Unlink, close the page or pull the cable: the FM-1 keeps what it has, and the page plays by itself again.

`docs/panel/sim/` is built from `app/`: `.\flash.ps1 -Sim` (or `sh tools/build_sim.sh`; it needs Emscripten) after a change there. The tests
say when it is behind. The link's messages: `app/ui/ox_link.c`.

The layout and the art come from OB-Xf's own theme: `python3 tools/gen_panel.py` (it needs [OB-Xf](https://github.com/surge-synthesizer/OB-Xf)
beside this repo, or `OBXF`, and a C compiler) after a change there or to the parameters' words.

## Layout

```
app/          the firmware: app.c, fm1.toml (build settings)
app/dsp/      the sound, no FM-1 code, builds anywhere: ox_osc, ox_filter, ox_env, ox_lfo (each on its own), ox_sound (a patch
              in the engine's units), ox_voice, ox_alloc (which voices a key gets), ox_synth (12 voices), ox_limit
app/seq/      the sequencer and metronome: JT-80x0's (mv_*: M-vance's files), behind ox_seq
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
