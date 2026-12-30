# Playing OB-X FM-1: every button and page

[Back to the front page](../README.md)

| | |
| --- | --- |
| Keys | play, with velocity; OCT- / OCT+ the octave (the button is lit while it is moved that way), both together: all notes off |
| PRESET | the next patch of the list, on every page; the list shows for 2 seconds. Empty slots are passed over |
| HOME | the patch, a scope, four knobs: cutoff, resonance, filter envelope, amp release, or the patch's own choice (GLO, HOME KNOBS). HOME again, or while the list shows: the patch list stays open; once more closes it |
| The patch list | PRESET or SELECT: the patch, which plays. KNOB 1 SOURCE: ALL (the five factory banks F1 .. F5, then yours), FAVS, U1 .. U8. KNOB 2 CATEGORY, with ALL: one of OB-Xf's 19, the factory's patches in it. KNOB 3 STAR: right stars, left unstars. KNOB 4 BACK: left, the sound from before you went through the list, unsaved edits and all; right, the new one again. An empty slot is OB-Xf's Init patch. PRESET stays in the source and category chosen, also after a power cycle; a program change to, or a save in, a place that is not in the list sets it to ALL |
| ALGORITHM | every page in turn |
| LFO, EDIT, ENV, SEL, FX, GLO, SEQ | a section (ARP's: held): the page it showed last; again: its next one |
| KNOB 1 .. 4 | the page's four; turned fast they go further. SELECT: the knob touched last, by its smallest step (a cent, 0.025 %) |
| SAVE | KNOB 1 the bank, KNOB 2 the slot (it says what it replaces), KNOB 3 the cursor in the name, KNOB 4 or SELECT the character. SAVE again writes; any other button leaves |
| FX | the effects, for every patch the same: chorus, delay and plate reverb |
| SEQ | the sequencer: LENGTH, QUANT, TRANSPOSE and its ROOT; again: the metronome |
| PLAY | starts the sequencer from bar 1, and stops it, on every page. Green while it plays, red while it records |
| REC | records the keys and the knobs on top of what is there; from stopped, after a bar's count. Again: only plays. Held for a second: CLEAR, once REC is pressed again |
| ARP | a tap: the arpeggiator on (lit) and off, on every page. Held for half a second: its pages; held again: the next |

| Section | Pages |
| --- | --- |
| LFO | LFO 1 and LFO 2 (rate and amounts, wave, what amount 1 and amount 2 go to), VIBRATO |
| EDIT | OSC 1, OSC 2, OSC 2 TO 1 (detune, sync, cross-mod), ENV TO PITCH, ENV TO PW, MIXER, TONE |
| ENV | FILTER ENV, AMP ENV, each with a second page (curve, velocity) |
| SEL | FILTER, FILTER TYPE, XPANDER |
| FX | EFFECTS (all on or off, the three levels), CHORUS (12 types: chorus, flanger, phaser; SYNC), DELAY (panned or mono, to 900 ms), DELAY SYNC, REVERB (size, damping), REVERB TONE (FREEZE too) |
| GLO | VOICE, UNISON, PITCH BEND, MASTER, VARIATION, PAN 1-4, PAN 5-8; HOME KNOBS; GLOBAL 1 (tempo, clock, MIDI channel, UNI MAX), GLOBAL 2 (theme, Bluetooth, velocity curve, BANKS: below), GLOBAL 3 (USB: below), CPU |

**BANKS** (GLOBAL 2, KNOB 4) is KEEP until you turn it. NEW U1 puts the 68 patches a new FM-1 has into U1 and keeps U2 to U8; CLEAR ALL does that and empties
U2 to U8. SAVE pressed twice within 5 seconds does it, and there is no undo: save your banks with the library page first. Any other page, or KEEP, leaves
everything as it is. The factory banks, their stars and the settings stay.

**USB** (GLOBAL 3, KNOB 1) is COMPUTER at every power-on. HOST lets a USB-MIDI controller play the FM-1, plugged straight in or through a hub.

- **The FM-1 gives it no power:** use a powered USB hub, or an OTG adapter with a power input.
- The page and the foot say what was found. It has to be a class-compliant USB-MIDI device; behind a hub, the first one is used.
- While on HOST there is no computer: no DAW, USB audio, web pages or updates. Turn KNOB 1 back, or switch the FM-1 off and on.
- Looking for a device can hold the screen and the FM-1's own keys for a moment, longer with a hub. What already sounds plays on.
- Unplugging the controller, or changing the setting, lets go of every note and puts the wheels and the pedal back.
- What the FM-1's keys play goes out to the device, if it takes MIDI. Its SysEx is ignored.

After an update the FM-1 may say **WHAT'S NEW**, once: any button or knob goes on. The keys play meanwhile.

- Values read as in the plugin. A knob drawn dim does nothing as the patch's other switches are.
- **Effects** are not saved in a patch: they stay as set when the patch changes, and over a power-off. One at level 0 costs nothing.
- **The sequencer** has one track of up to 32 bars and 256 notes, **kept until power-off**. TRANSPOSE: while it plays and does not record,
  a key moves the line from its next note instead of sounding; ROOT's note in the octave from C4 plays it as recorded. It follows a MIDI START, STOP
  and clock with CLOCK on AUTO. Settings are not written to the flash while it runs.
- **Knobs are recorded** too: every parameter of the patch, turned on the FM-1 or on the web panel, and MIDI's mod wheel, pitch wheel and
  sustain pedal, at their full resolution, 1,024 points besides the notes. Turned again while it records, a knob replaces what it did there;
  turned while it only plays, it is yours until bar 1. STOP puts the patch back as it was: what the sequencer moves is not an edit, and SAVE
  does not keep it. The effects', the sequencer's and the arpeggiator's own knobs are not recorded.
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
