# The web panel

[Back to the front page](../README.md)

Open **[the panel](https://bk40-home.github.io/OB-XFm-1/panel/)** in Chrome or Edge (from your own copy: `.\flash.ps1 -Serve`, or `python3 tools/serve.py`, then `http://localhost:8002/panel/`): OB-Xf's panel playing this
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

`docs/panel/sim/` is built from `app/`: `.\flash.ps1 -Sim` (or `sh tools/build_sim.sh`; it fetches Zig, once) after a change there. The tests
say when it is behind. The link's messages: `app/ui/ox_link.c`.

The layout and the art come from OB-Xf's own theme: `python3 tools/gen_panel.py` (it needs [OB-Xf](https://github.com/surge-synthesizer/OB-Xf)
beside this repo, or `OBXF`, and a C compiler) after a change there or to the parameters' words.
