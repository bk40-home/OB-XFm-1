#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
"""tools/cpu.py against the firmware's own answers (the simulator's, app/tests/remote.txt's output on stdin) and a pretend FM-1
(sh tests/run_tests.sh). No MIDI, no mido."""
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import cpu

frames = [bytes.fromhex(m) for m in re.findall(r"sysex< F0 ([0-9A-F ]+) F7", sys.stdin.read())]
real = [cpu.parse(f) for f in frames]
KEYS = {"build", "ms", "cpu", "peak", "voices", "xruns", "left", "cores", "stack", "loop", "test", "bt", "linked", "btin", "fx"}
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
        if m.type != "sysex": return
        d, f = m.data, self.f
        assert tuple(d[:3]) == cpu.OX
        if d[3] == cpu.TEST: f["test"] = d[4]
        if d[3] == cpu.BLUETOOTH: f["bt"], f["linked"], self.phone = 2 * d[4], 0, False
        if f["bt"] == 2 and d[3] == cpu.FIGURES:
            if self.phone: f["linked"] = 1; f["btin"] += 4
        f["voices"] = 12 if f["test"] else 0
        f["cpu"] = [10, 500, 540, 700][f["test"]] + 5 * f["bt"] + 20 * f["linked"]
        f["peak"], f["fx"] = f["cpu"] + 15, 160 * (f["test"] == 3)
        text = " ".join(f"{k}={v}" for k, v in f.items()).encode()
        self.q += [SimpleNamespace(type="note_on"), SimpleNamespace(type="sysex", data=(*cpu.OX, 64, *text))]

    def iter_pending(self):
        q, self.q = self.q, []
        return q

    def says(self, s):
        self.said.append(s)
        if "connect the phone" in s: self.phone = True

    def close(self): pass


def fm1(fake): return cpu.FM1(fake, fake, lambda t, **k: SimpleNamespace(type=t, **k))


cpu.time = SimpleNamespace(monotonic=time.monotonic, sleep=lambda s: time.sleep(s / 100))       # (quick)
with tempfile.TemporaryDirectory() as d:
    cpu.OUT = Path(d) / "cpu"
    dev = Fake()
    rows = cpu.readings(fm1(dev), 0.05, dev.says, patience=2)
    assert [r["bt"] for r in rows][0::3] == ["off", "on", "connected"] and [r["test"] for r in rows] == ["voice", "lfos", "fx"] * 3, rows
    assert rows[1]["cpu"] == 54.0 and rows[7]["cpu"] == 57.0 and rows[7]["bt_msgs"] > 0 and all(r["xruns"] == 0 for r in rows)
    assert dev.f["test"] == 0 and dev.f["bt"] == 2 and all(s in (cpu.OUT / "last.txt").read_text() for s in ("within the 60 %", "within the 80 %", "block: 16.0 %"))
    dev.f["build"] += 1                                             # another build: compared with this one
    rows = cpu.readings(fm1(dev), 0.05, dev.says, patience=2)
    assert re.search(r"lfos +off +54.0 +54.0 +55.5 +54.0", (cpu.OUT / "last.txt").read_text()), (cpu.OUT / "last.txt").read_text()
    assert len(cpu.past(cpu.OUT / "readings.tsv")) == 18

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


class Host:
    """the firmware itself, in its simulator (argv[1]); its time goes as fast as it can"""
    def __init__(self, path, out):
        self.p = subprocess.Popen(["stdbuf", "-oL", path, "/dev/stdin", out], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.sent, self.t = [], 0.0
        self.do("wait 1200")

    def do(self, *lines):
        self.p.stdin.write(("\n".join(lines) + "\n").encode())
        self.p.stdin.flush()

    def send(self, m):
        if m.type == "sysex":
            self.sent.append(m.data)
            self.do("sysex F0" + "".join(f"{b:02X}" for b in m.data) + "F7")
        else:
            self.do(f"midi {0x90 | m.channel if m.type == 'note_on' else 0x80 | m.channel:02X} {m.note:02X} {m.velocity:02X}")

    def iter_pending(self):
        self.do("sysex_out", "expect test -1")                      # (its FAIL: all before it is out)
        out = []
        for l in iter(self.p.stdout.readline, b""):
            m = re.match(rb"\s*sysex< F0 ([0-9A-F ]+) F7", l)
            if m: out.append(SimpleNamespace(type="sysex", data=tuple(bytes.fromhex(m[1].decode()))))
            if b"expect test" in l: break
        return out

    def sleep(self, s):
        self.t += s
        self.do(f"wait {max(1, round(s * 200))}")                   # (a fifth of it: quicker)


with tempfile.TemporaryDirectory() as d:                            # --linked, with the firmware
    cpu.OUT = Path(d) / "cpu"
    host = Host(sys.argv[1], d)
    cpu.time = SimpleNamespace(monotonic=lambda: host.t, sleep=host.sleep)
    dev = cpu.FM1(host, host, lambda t, **k: SimpleNamespace(type=t, **k))
    host.do("turn PRESET 6", "wait 50", "turn K1 5", "wait 50")
    page = cpu.Page(dev)
    was = page.on()
    page.send(cpu.LINK, 0)
    rows = cpu.linked(dev, 1.0, lambda s: None)
    assert [r["label"] for r in rows] == ["not-linked", "linked-still", "linked-notes", "linked-knob"], rows
    assert all(r["voices"] == 12 for r in rows), rows
    assert sum(m[3] == cpu.SET for m in host.sent) > 60 and "A knob turning on the page" in (cpu.OUT / "last_linked.txt").read_text()
    assert was[3] & 1 and page.on() == was, "the patch that was there did not come back"
    host.p.stdin.close()
print(f"cpu_test: {len(real)} of the firmware's answers, the readings, listening, the link: ok")
