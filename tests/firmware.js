// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The firmware as a web page's io, for the tests: its simulator (app/build/host) with the script on stdin, a line at a time.
"use strict";
const assert = require("node:assert/strict"), fs = require("node:fs"), path = require("node:path"), {spawn} = require("node:child_process");
const ROOT = path.join(__dirname, "..");
const hex = b => Buffer.from(b).toString("hex");

/* dir: build/DIR keeps its files. run(line): a line of the script; expect: one that is checked; look: what it is now */
function firmware(bin, dir) {
  const out = path.join(ROOT, "build", dir);
  fs.mkdirSync(out, {recursive: true});
  const ps = spawn("sh", ["-c", 'cat | stdbuf -oL "$0" /dev/stdin "$1"', bin, out], {stdio: ["pipe", "pipe", "inherit"]});     /* (cat: Node's own stdin is a socket, which cannot be opened by name) */
  const listeners = new Set(), waits = [];
  let text = "";
  const cmd = s => ps.stdin.write(s + "\n");
  ps.stdout.on("data", d => {
    text += d;
    for (let n; (n = text.indexOf("\n")) >= 0;) {
      const l = text.slice(0, n);
      text = text.slice(n + 1);
      const m = l.match(/^\s*sysex< (F0 [0-9A-F ]+)$/);
      if (m) { const b = Uint8Array.from(m[1].split(" ").map(x => parseInt(x, 16))); listeners.forEach(f => f(b)); }
      else if (/^\s*(ok|FAIL)/.test(l) && waits.length) waits.shift()(l);
    }
  });
  const io = {
    send(b) { cmd("sysex " + hex(b)); cmd("wait 5"); cmd("sysex_out"); },
    listen(f) { listeners.add(f); return () => listeners.delete(f); },
    close() { clearInterval(pump); cmd("wait 1"); ps.stdin.end(); },
    run: cmd,
    look: async what => { const l = await new Promise(z => { waits.push(z); cmd("expect " + what + " -99999"); }); return +l.match(/(-?\d+)\D*$/)[1]; },     /* what it is (its FAIL says so) */
    expect: async (what, v) => { const l = await new Promise(z => { waits.push(z); cmd("expect " + what + " " + v); }); assert.match(l, /^\s*ok/, l); },
  };
  cmd("wait 1200");
  const pump = setInterval(() => { cmd("wait 20"); cmd("sysex_out"); }, 10);                       /* time goes on, twice as fast */
  return io;
}

module.exports = {firmware};
