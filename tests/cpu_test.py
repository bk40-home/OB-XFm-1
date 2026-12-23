#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""tools/cpu.py against the firmware's own answers (the simulator's, app/tests/remote.txt's output on stdin) and a pretend FM-1
(sh tests/run_tests.sh). No MIDI, no mido."""
import re
import sys
import tempfile
import time
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import cpu

frames = [bytes.fromhex(m) for m in re.findall(r"sysex< F0 ([0-9A-F ]+) F7", sys.stdin.read())]
real = [cpu.parse(f) for f in frames]
KEYS = {"build", "ms", "cpu", "peak", "voices", "xruns", "left", "cores", "stack", "loop", "test", "bt", "linked", "btin"}
assert len(real) >= 5 and all(r and set(r) == KEYS for r in real), real
assert real[0]["test"] == 0 and any(r["test"] == 2 and r["voices"] == 12 for r in real) and any(r["bt"] == 0 for r in real)
assert cpu.parse(b"\x7d\x53\x52\x01") is None and cpu.parse(b"") is None


class Fake:
    """answers as ox_remote.c does; the phone connects once it is told to (says)"""
    def __init__(self):
        self.f = dict(real[0], cpu=0, peak=0, xruns=3, left=0)
        self.q, self.phone, self.dead, self.said = [], False, False, []

    def send(self, m):
        if self.dead:
            raise RuntimeError("unplugged")
        d, f = m.data, self.f
        assert tuple(d[:3]) == cpu.OX
        if d[3] == cpu.TEST: f["test"] = d[4]
        if d[3] == cpu.BLUETOOTH: f["bt"], f["linked"], self.phone = 2 * d[4], 0, False
        if f["bt"] == 2 and d[3] == cpu.FIGURES:
            if self.phone: f["linked"] = 1; f["btin"] += 4
        f["voices"] = 12 if f["test"] else 0
        f["cpu"] = [10, 500, 540][f["test"]] + 5 * f["bt"] + 20 * f["linked"]
        f["peak"] = f["cpu"] + 15
        text = " ".join(f"{k}={v}" for k, v in f.items()).encode()
        self.q += [SimpleNamespace(type="note_on"), SimpleNamespace(type="sysex", data=(*cpu.OX, 64, *text))]

    def iter_pending(self):
        q, self.q = self.q, []
        return q

    def says(self, s):
        self.said.append(s)
        if "connect the phone" in s: self.phone = True

    def close(self): pass


def fm1(fake): return cpu.FM1(fake, fake, lambda t, data: SimpleNamespace(type=t, data=data))


cpu.time = SimpleNamespace(monotonic=time.monotonic, sleep=lambda s: time.sleep(s / 100))       # (quick)
with tempfile.TemporaryDirectory() as d:
    cpu.OUT = Path(d) / "cpu"
    dev = Fake()
    rows = cpu.readings(fm1(dev), 0.05, dev.says, patience=2)
    assert [r["bt"] for r in rows][0::2] == ["off", "on", "connected"] and [r["test"] for r in rows] == ["voice", "lfos"] * 3, rows
    assert rows[1]["cpu"] == 54.0 and rows[5]["cpu"] == 57.0 and rows[5]["bt_msgs"] > 0 and all(r["xruns"] == 0 for r in rows)
    assert dev.f["test"] == 0 and dev.f["bt"] == 2 and "within the 60 %" in (cpu.OUT / "last.txt").read_text()
    dev.f["build"] += 1                                             # another build: compared with this one
    rows = cpu.readings(fm1(dev), 0.05, dev.says, patience=2)
    assert re.search(r"lfos +off +54.0 +54.0 +55.5 +54.0", (cpu.OUT / "last.txt").read_text()), (cpu.OUT / "last.txt").read_text()
    assert len(cpu.past(cpu.OUT / "readings.tsv")) == 12

    said, dev, n = [], Fake(), [0]                                  # --listen: orders, nonsense, the cable out and in
    script = {2: "reading voice 1 a/b\nformat c:\ntest 9\n", 5: "bluetooth off\nnow\n", 9: "stop\n"}

    def connect():
        dev.dead = False
        return fm1(dev)

    def tick(s):
        if s != 0.77: return time.sleep(s / 100)
        n[0] += 1
        if n[0] == 7: dev.dead = True
        if n[0] in script: (cpu.OUT / "ask.txt").write_text(script[n[0]])
        time.sleep(0.001)

    cpu.time.sleep = tick
    cpu.listen(connect, said.append, every=0.77)
    log = "\n".join(said)
    assert log.count("not understood") == 2 and "voice" in log and "Bluetooth off" in log and "stopped, as asked" in log, log
    assert log.count("FM-1 found") == 2 and "no FM-1" in log and dev.f["bt"] == 0, log
    assert "CPU" in (cpu.OUT / "live.txt").read_text() and cpu.past(cpu.OUT / "readings.tsv")[-1]["label"] == "ab"
print(f"cpu_test: {len(real)} of the firmware's answers, the readings, listening: ok")
