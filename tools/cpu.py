#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""The FM-1's CPU figures on the computer, over USB-MIDI (app/ui/ox_remote.c answers). On Windows: ..\\cpu.ps1

    cpu.py                 the readings: Bluetooth off, on, and connected (it waits for the phone); a table, compared with
                           the build before
    cpu.py --linked        what the web panel's link costs (docs/panel, app/ui/ox_link.c): this program does what the page
                           does, since Windows gives the port to one program: linked and still, and a knob turned 30 times
                           a second under 12 held notes of the dearest voice. The patch that was there comes back
    cpu.py --now           one line of what the FM-1 is doing now
    cpu.py --listen        stays on: writes the figures to build/cpu/live.txt every second, and does what
                           build/cpu/ask.txt says (below), so the readings can be asked for from elsewhere
    --port NAME            a MIDI port by part of its name      --secs N   a reading's length (10)

Kept in build/cpu/ (git ignores it): readings.tsv, a line a reading; last.txt, the last table; listen.log.
ask.txt, a line each, taken away when read:   reading [voice|lfos|fx|none] [SECONDS] [LABEL]    test off|voice|lfos|fx
                                              bluetooth on|off    now    stop
Nothing else is understood. Needs mido and python-rtmidi, as flash.ps1 does."""
import argparse
import os
import re
import sys
import time
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "cpu"
OX = (0x7D, 0x4F, 0x58)
FIGURES, TEST, BLUETOOTH, PEAK, ANSWER = 1, 2, 3, 4, 64
PLAY, LINK, SET, GO, WHOLE = 20, 21, 22, 23, 82       # ox_link.c's and ox_library.c's
RENEW, TURNS = 10.0, 30                               # s; a second: docs/panel/link.js
TESTS = {"none": None, "off": 0, "voice": 1, "lfos": 2, "fx": 3}
BT = {0: "off", 1: "starting", 2: "on", 3: "failed"}
COLUMNS = ["when", "build", "label", "test", "bt", "secs", "cpu", "cpu_max", "peak", "voices", "xruns", "left", "loop", "bt_msgs", "cores", "stack"]
AIM, LATE = 60.0, 87.5        # %, what the render should stay under; where voices begin to be left out
AIM_FX, PEAK_FX = 80.0, 90.0  # the same with every effect on (Kris, 23 Dec 2026)


def parse(data):
    """an answer's SysEx data (no F0, no F7) -> {name: number}, or None"""
    d = bytes(data)
    if len(d) < 5 or tuple(d[:3]) != OX or d[3] != ANSWER:
        return None
    return {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", d[4:].decode("ascii", "replace"))}


class Lost(Exception):
    pass


class FM1:
    def __init__(self, inp, out, message):
        self.inp, self.out, self.message = inp, out, message

    def ask(self, *cmd):
        """a request -> the figures after it"""
        for _ in range(3):
            try:
                for _ in self.inp.iter_pending():       # (what it said before, notes too)
                    pass
                self.out.send(self.message("sysex", data=[*OX, *cmd]))
                end = time.monotonic() + 1.0
                while time.monotonic() < end:
                    for m in self.inp.iter_pending():
                        f = parse(m.data) if m.type == "sysex" else None
                        if f:
                            return f
                    time.sleep(0.005)
            except Exception as e:                      # (python-rtmidi's errors are not OSError)
                raise Lost(str(e)) from e
        raise Lost("no answer: is this build on it (cpu.ps1 needs the one that answers), and nothing else using the port?")


def summed(*body):
    """a command of the library's or the link's: its last byte makes the sum 0 in 7 bits"""
    return (*body, -sum(body) & 127)


# ox_state.c test_patch with the LFOs, by the parameters' names: the page's link can't turn a knob on the CPU page's own test
# (a turn ends it), so the same patch is played
DEAREST = dict(Polyphony=11, Osc1PulseWave=1, Osc2PulseWave=1, Osc2Pitch=3107, OscPW=1600, OscCrossmod=500, OscSync=1, Osc1Mix=3200, Osc2Mix=3200,
               RingModMix=1600, NoiseMix=400, FilterCutoff=2000, FilterResonance=2000, FilterMode=1200, Filter4PoleMode=1, FilterEnvAmount=1200,
               FilterEnvAttack=2400, FilterEnvDecay=2800, FilterEnvSustain=2000, EnvToPitchAmount=300, EnvToPWAmount=1000, Volume=400)
LFO_TO = ("Osc1Pitch", "Osc2Pitch", "FilterCutoff", "Osc1PW", "Osc2PW", "Volume")
for _n, _rate in ((1, 2000), (2, 2200)):
    DEAREST.update({f"LFO{_n}{k}": v for k, v in dict(Rate=_rate, ModAmount1=600, ModAmount2=1000, Wave1=800, Wave2=2800, Wave3=2800, PW=1000).items()})
    DEAREST.update({f"LFO{_n}To{t}": 1 for t in LFO_TO})
CHORD = [60 + 5 * i - (23 if i >= 6 else 0) for i in range(12)]                 # test_set's


def dearest():
    """-> its record in 7 bits, and the cutoff's number"""
    sys.path.insert(0, str(ROOT / "tools" / "patch"))
    import ox_params as P
    at, q = {p[0]: i for i, p in enumerate(P.PARAMS)}, list(P.DEFAULT_Q)
    for k, v in DEAREST.items():
        q[at[k]] = v
    rec, out = P.pack(q, "CPU TEST"), []
    for i in range(0, len(rec), 7):
        g = rec[i:i + 7]
        out += [sum((b >> 7) << k for k, b in enumerate(g)), *(b & 127 for b in g)]
    return out, at["FilterCutoff"]


class Page:
    """the web panel's side of the link, as docs/panel/link.js has it"""
    def __init__(self, fm1):
        self.fm1, self.renewed, self.turning, self.n = fm1, 0.0, None, 0

    def send(self, *body):
        self.fm1.out.send(self.fm1.message("sysex", data=[*OX, *summed(*body)]))

    def on(self):
        """linked -> the 82's data: bank slot slots-1 flags tempo tempo uni record"""
        for _ in range(3):
            self.send(LINK, 1)
            self.renewed = time.monotonic()
            end = time.monotonic() + 1.0
            while time.monotonic() < end:
                for m in self.fm1.inp.iter_pending():
                    if m.type == "sysex" and tuple(m.data[:4]) == (*OX, WHOLE):
                        return list(m.data[4:-1])
                time.sleep(0.005)
        raise Lost("this build does not know the link: install this one (flash.ps1)")

    def rest(self, secs):
        """in place of a sleep: the page's messages meanwhile"""
        end = time.monotonic() + secs
        while time.monotonic() < end:
            if time.monotonic() - self.renewed > RENEW:
                self.send(LINK, 1)
                self.renewed = time.monotonic()
            if self.turning is not None:            # up and down, 40 a turn as a knob's 1 %
                self.n += 1
                v = 1000 + 40 * abs(self.n % 100 - 50)
                self.send(SET, self.turning, v >> 7, v & 127)
            time.sleep(1.0 / TURNS)


def linked(fm1, secs, say=print):
    """four readings: the CPU page's test, then the link; the same with a page's patch and held notes, then a knob turning"""
    rows, before, page, was = [], past(OUT / "readings.tsv"), Page(fm1), None
    note = lambda kind, ch: [fm1.out.send(fm1.message(kind, channel=ch, note=n, velocity=100)) for n in CHORD]

    def one(label, test, rest=None):
        say(f"  reading: {label} ({secs:g} s) ...")
        rows.append(reading(fm1, test, secs, label, rest=rest))
        keep(rows[-1])

    channel = 0
    try:
        was = page.on()
        channel = max(0, (was[3] >> 2) - 1)
        page.send(LINK, 0)
        one("not-linked", TESTS["lfos"])
        page.on()
        one("linked-still", TESTS["lfos"], page.rest)
        fm1.ask(TEST, 0)
        rec, cutoff = dearest()
        page.send(PLAY, *rec)
        page.rest(0.3)
        note("note_on", channel)
        page.rest(2.0)
        one("linked-notes", None, page.rest)
        page.turning = cutoff
        page.rest(1.0)
        one("linked-knob", None, page.rest)
    finally:                                            # as it was: its slot's patch, or the edited one
        page.turning = None
        note("note_off", channel)
        fm1.ask(TEST, 0)
        if was:
            if was[3] & 1:
                page.send(PLAY, *was[7:])
            else:
                page.send(GO, was[0], was[1])
        page.send(LINK, 0)
    still, knob = rows[1]["cpu"] - rows[0]["cpu"], rows[3]["cpu"] - rows[2]["cpu"]
    text = (f"{datetime.now():%Y-%m-%d %H:%M}  build {rows[-1]['build']}  the web panel's link\n\n{table(rows, before, True)}\n\n"
            f"Linked and still: {still:+.1f} %.  A knob turning on the page: {knob:+.1f} %.\n{verdict(rows)}\n")
    if any(r["voices"] < 12 for r in rows):
        text += "Fewer than 12 voices sounded in one of them: read again, hands off the keys.\n"
    (OUT / "last_linked.txt").write_text(text, encoding="utf-8", newline="\n")
    say("\n" + text + f"\nKept in {OUT}")
    return rows


def state(f):
    return "connected" if f["linked"] else BT.get(f["bt"], "?")


def reading(fm1, test, secs, label, rest=None):
    """one reading -> a row. The test runs a moment before the peak is held from new. test None: whatever is playing.
    rest(s): waits, and may talk to the FM-1 meanwhile"""
    rest = rest or time.sleep
    if test is not None:
        fm1.ask(TEST, test)
        rest(2.0)
    a = f = fm1.ask(PEAK)
    rest(1.5)                                     # the average is a second's: one that began after this
    got = []
    end = time.monotonic() + secs
    while time.monotonic() < end or not got:
        rest(min(1.0, secs))
        f = fm1.ask(FIGURES)
        got.append(f)
        if test and f["test"] != test:
            raise ValueError("the CPU page was left while it was read: the test stopped")
    states = {state(g) for g in got}
    return dict(when=datetime.now().strftime("%Y-%m-%d %H:%M:%S"), build=f"{f.get('build', 0):08x}", label=label or "-",
                test={None: "none", 0: "off", 1: "voice", 2: "lfos", 3: "fx"}[test], bt=states.pop() if len(states) == 1 else "changed",
                secs=secs, cpu=round(sum(g["cpu"] for g in got) / len(got) / 10, 1), cpu_max=max(g["cpu"] for g in got) / 10,
                peak=f["peak"] / 10, voices=min(g["voices"] for g in got), xruns=f["xruns"] - a["xruns"], left=f["left"] - a["left"],
                loop=min(g["loop"] for g in got), bt_msgs=f["btin"] - a["btin"], cores=f["cores"], stack=f["stack"],
                fx=max(g.get("fx", 0) for g in got) / 10)


def past(path):
    """the rows kept so far"""
    if not path.exists():
        return []
    lines = [l.split("\t") for l in path.read_text(encoding="utf-8").splitlines()]
    return [dict(zip(COLUMNS, l)) for l in lines[1:] if len(l) == len(COLUMNS)]


def keep(row):
    OUT.mkdir(parents=True, exist_ok=True)
    p = OUT / "readings.tsv"
    new = not p.exists()
    with p.open("a", encoding="utf-8", newline="\n") as f:
        if new:
            f.write("\t".join(COLUMNS) + "\n")
        f.write("\t".join(str(row[c]).replace("\t", " ") for c in COLUMNS) + "\n")


def table(rows, before, by_label=False):
    """the readings as text; before: older rows, the newest last, for the column BEFORE (the same test and Bluetooth state,
    another build). by_label: the readings of the link, which are compared only with their own kind"""
    name = f"{'READING':13} " if by_label else ""
    t = [name + f"{'TEST':6} {'BLUETOOTH':10} {'CPU %':>6} {'MOST':>6} {'PEAK':>6} {'BEFORE':>7} {'VOICES':>7} {'XRUNS':>6} {'LEFT':>5} {'LOOP/S':>7} {'BT MSGS':>8}"]
    for r in rows:
        old = [b for b in before if b["test"] == r["test"] and b["bt"] == r["bt"] and b["build"] != r["build"]
               and (b["label"] == r["label"] if by_label else not b["label"].startswith("linked-"))]
        t.append((f"{r['label']:13} " if by_label else "") + f"{r['test']:6} {r['bt']:10} {r['cpu']:6.1f} {r['cpu_max']:6.1f} {r['peak']:6.1f} {old[-1]['cpu'] if old else '-':>7} "
                 f"{r['voices']:7} {r['xruns']:6} {r['left']:5} {r['loop']:7} {r['bt_msgs']:8}")
    return "\n".join(t)


def verdict(rows):
    out = []
    for name, some, aim in (("Worst average", [r for r in rows if r["test"] != "fx"], AIM), ("With every effect on", [r for r in rows if r["test"] == "fx"], AIM_FX)):
        if some:
            worst = max(r["cpu_max"] for r in some)
            out.append(f"{name} {worst:.1f} %: " + (f"within the {aim:.0f} % aim." if worst <= aim else f"OVER the {aim:.0f} % aim.")
                       + (f" The effects' part, the dearest block: {max(r['fx'] for r in some):.1f} %." if aim == AIM_FX else ""))
    if any(r["left"] for r in rows):
        out.append("Voices were LEFT OUT: the render ran out of time.")
    if any(r["xruns"] for r in rows):
        out.append("There were XRUNS: a block came late.")
    if any(r["cores"] != 2 for r in rows):
        out.append("It ran on ONE CORE: power it off and on, and read again.")
    if any(r["peak"] > (PEAK_FX if r["test"] == "fx" else LATE) for r in rows):
        out.append("The peak is over its limit (87.5 %, where voices are left out; 90 with the effects).")
    if any(r["bt"] == "connected" and not r["bt_msgs"] for r in rows):
        out.append("Connected, but no notes came in from the phone: that reading does not count its MIDI.")
    return "\n".join(out)


def wait_for(fm1, ok, secs):
    end = time.monotonic() + secs
    while time.monotonic() < end:
        if ok(fm1.ask(FIGURES)):
            return True
        time.sleep(0.5)
    return False


def readings(fm1, secs, say=print, patience=120):
    """the three states, each with the voice alone, with the LFOs, and with every effect as well"""
    first, before, rows = fm1.ask(FIGURES), past(OUT / "readings.tsv"), []

    def each(what):
        for t in ("voice", "lfos", "fx"):
            say(f"  reading: {what}, {t} ({secs:g} s) ...")
            rows.append(reading(fm1, TESTS[t], secs, "auto"))
            keep(rows[-1])

    try:
        fm1.ask(BLUETOOTH, 0)
        wait_for(fm1, lambda f: state(f) == "off", 5)
        each("Bluetooth off")
        fm1.ask(BLUETOOTH, 1)
        if wait_for(fm1, lambda f: f["bt"] == 2, 15):
            each("Bluetooth on")
            say(f"\nNow connect the phone to the FM-1 and keep playing notes ({patience} s to connect; Ctrl+C to leave this one out).")
            try:
                if wait_for(fm1, lambda f: f["linked"], patience):
                    say("Connected. Play!")
                    time.sleep(3)
                    each("phone connected")
                else:
                    say("No phone connected: that reading is left out.")
            except KeyboardInterrupt:
                say("Left out.")
        else:
            say("Bluetooth did not start: its readings are left out.")
    finally:                                            # as it was
        fm1.ask(TEST, 0)
        fm1.ask(BLUETOOTH, 0 if first["bt"] == 0 else 1)
    text = f"{datetime.now():%Y-%m-%d %H:%M}  build {rows[-1]['build']}  C1 stack {rows[-1]['stack']} bytes\n\n{table(rows, before)}\n\n{verdict(rows)}\n"
    (OUT / "last.txt").write_text(text, encoding="utf-8", newline="\n")
    say("\n" + text + f"\nKept in {OUT}")
    return rows


def line(f):
    return (f"{datetime.now():%H:%M:%S}  CPU {f['cpu'] / 10:.1f} %  peak {f['peak'] / 10:.1f} %  voices {f['voices']}  xruns {f['xruns']}  "
            f"left out {f['left']}  cores {f['cores']}  loop {f['loop']}/s  test {['off', 'voice', 'lfos', 'fx'][f['test']]}  Bluetooth {state(f)}  "
            f"BT messages {f['btin']}")


def obey(fm1, order, log):
    """one line of ask.txt; False: stop"""
    w = order.split()
    if w == ["stop"]:
        log("stopped, as asked")
        return False
    if w == ["now"]:
        log(line(fm1.ask(FIGURES)))
    elif len(w) == 2 and w[0] == "test" and TESTS.get(w[1]) is not None:
        log("test " + w[1] + ": " + line(fm1.ask(TEST, TESTS[w[1]])))
    elif len(w) == 2 and w[0] == "bluetooth" and w[1] in ("on", "off"):
        log("bluetooth " + w[1] + ": " + line(fm1.ask(BLUETOOTH, int(w[1] == "on"))))
    elif w and w[0] == "reading" and len(w) <= 4 and (len(w) < 2 or w[1] in ("none", "voice", "lfos", "fx")) and (len(w) < 3 or re.fullmatch(r"\d{1,3}", w[2])):
        test, secs = w[1] if len(w) > 1 else "lfos", max(1, min(300, int(w[2]) if len(w) > 2 else 10))
        before = past(OUT / "readings.tsv")
        log(f"reading {test}, {secs} s ...")
        r = reading(fm1, TESTS[test], secs, re.sub(r"[^\w.-]", "", w[3])[:40] if len(w) > 3 else "asked")
        keep(r)
        log("\n" + table([r], before) + "\n" + verdict([r]))
    else:
        log("not understood: " + repr(order[:80]))
    return True


def listen(connect, say=print, every=1.0):
    """until Ctrl+C or stop; an FM-1 unplugged or restarted is looked for again"""
    OUT.mkdir(parents=True, exist_ok=True)
    asks, live = OUT / "ask.txt", OUT / "live.txt"

    def log(s):
        say(s)
        with (OUT / "listen.log").open("a", encoding="utf-8", newline="\n") as f:
            f.write(f"{datetime.now():%Y-%m-%d %H:%M:%S}  {s}\n")

    def show(s):
        tmp = OUT / "live.tmp"
        tmp.write_text(s + "\n", encoding="utf-8", newline="\n")
        try:
            os.replace(tmp, live)
        except OSError:                                 # (Windows: someone reads it just now)
            pass

    if asks.exists():
        asks.unlink()                                   # (from another day)
    log("listening")
    fm1, told = None, False
    try:
        while True:
            try:
                if fm1 is None:
                    fm1 = connect()
                    fm1.ask(FIGURES)
                    log("FM-1 found")
                    told = False
                orders = []
                if asks.exists():
                    orders = asks.read_text(encoding="utf-8", errors="replace").splitlines()[:20]
                    asks.unlink()
                for o in orders:
                    try:
                        if o.strip() and not obey(fm1, o.strip(), log):
                            return
                    except ValueError as e:
                        log(str(e))
                show(line(fm1.ask(FIGURES)))
            except (Lost, LookupError) as e:
                if fm1 is not None:
                    close(fm1)
                fm1 = None
                if not told:
                    log(f"no FM-1: {e}")
                    told = True
                show(f"{datetime.now():%H:%M:%S}  no FM-1")
            except OSError as e:                        # ask.txt being written
                say(f"(again in a moment: {e})")
            time.sleep(every)
    except KeyboardInterrupt:
        log("stopped")
    finally:
        if fm1 is not None:
            close(fm1)


def close(fm1):
    for p in (fm1.inp, fm1.out):
        try:
            p.close()
        except Exception:
            pass


def main():
    a = argparse.ArgumentParser(description="The FM-1's CPU figures over USB-MIDI")
    a.add_argument("--now", action="store_true")
    a.add_argument("--listen", action="store_true")
    a.add_argument("--linked", action="store_true")
    a.add_argument("--port")
    a.add_argument("--secs", type=float, default=10.0)
    a = a.parse_args()
    try:
        import mido
        mido.get_input_names()
    except ImportError:
        print("mido / python-rtmidi missing: py -m pip install mido python-rtmidi")
        return 2
    sys.path.insert(0, str(ROOT / "base" / "tools"))
    import fm1ports

    def connect():
        inp, out, _ = fm1ports.connect(a.port, names=("OB-X",), mido=mido)
        return FM1(inp, out, mido.Message)

    if a.listen:
        listen(connect)
        return 0
    try:
        fm1 = connect()
    except LookupError as e:
        print(e)
        return 3
    try:
        if a.now:
            print(line(fm1.ask(FIGURES)))
        elif a.linked:
            linked(fm1, max(1.0, a.secs))
        else:
            readings(fm1, max(1.0, a.secs))
        return 0
    except (Lost, ValueError) as e:
        print(e)
        return 4
    except KeyboardInterrupt:
        print("stopped")
        return 1
    finally:
        close(fm1)


if __name__ == "__main__":
    sys.exit(main())
