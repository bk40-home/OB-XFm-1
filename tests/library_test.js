// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kris Bishop (bk40-home)
// The library page's adapter, in Node (sh tests/run_tests.sh):
//   node tests/library_test.js DATA.json KIT [HOST]        [--files DIR OUT]
// DATA: tools/gen_library_page.py --data. KIT: fm1-kit. HOST: the firmware in fm1-base's simulator: the transfers are done with
// it as well as with the Sandbox's pretend FM-1, the same checks for both.
// --files DIR OUT: only every .fxp under DIR, a line each in OUT: path, record in hex (tools/patch/check.sh compares them).
"use strict";
const assert = require("node:assert/strict"), fs = require("node:fs"), path = require("node:path"), {spawn} = require("node:child_process");
const [dataFile, kit, host, ...more] = process.argv.slice(2), ROOT = path.join(__dirname, "..");
globalThis.FK_DATA = JSON.parse(fs.readFileSync(dataFile, "utf8"));
for (const f of ["model.js", "zip.js"]) require(path.resolve(kit, "library", f));
for (const f of ["adapter-obxfm1.js", "mock-obxfm1.js"]) require(path.join(ROOT, "library", f));
const FK = globalThis.FK, A = FK.adapter, M = FK.oxf, P = globalThis.FK_DATA.params;
const hex = b => Buffer.from(b).toString("hex"), same = (a, b, why) => assert.equal(a && A.fingerprint(a), b && A.fingerprint(b), why);

if (host === "--files") {
  const [dir, out] = more, lines = [];
  const walk = d => fs.readdirSync(d, {withFileTypes: true}).forEach(e => {
    const f = path.join(d, e.name);
    if (e.isDirectory()) walk(f);
    else if (/\.fxp$/i.test(f)) { const p = A.parseFile(f, new Uint8Array(fs.readFileSync(f))); lines.push(path.relative(dir, f) + "\t" + (p ? hex(M.pack(p[0])) : "-")); }
  });
  walk(dir);
  fs.writeFileSync(out, lines.join("\n") + "\n");
  process.exit(0);
}

/* the firmware as the page's io: its simulator's script on stdin, a line at a time */
function firmware(bin) {
  const out = path.join(ROOT, "build/library");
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
    expect: async (what, v) => { const l = await new Promise(z => { waits.push(z); cmd("expect " + what + " " + v); }); assert.match(l, /^\s*ok/, l); },
  };
  cmd("wait 1200");
  const pump = setInterval(() => { cmd("wait 20"); cmd("sysex_out"); }, 10);                       /* time goes on, twice as fast */
  return io;
}

async function transfers(io, who) {
  const fac = A.factory(), all = fac.flatMap(b => b.slots).filter(Boolean), U = n => A.deviceBanks[n - 1].id;
  const id = await A.device.identify(io);
  assert.match(id.product, A.product, who);
  assert.match(id.version, /^(sandbox|build [0-9a-f]{8})$/, who);
  assert.equal((await A.device.read(io, U(1), 128)).filter(Boolean).length, 0, who + ": U1 starts empty");
  let seen = 0;
  const f3 = await A.device.read(io, 2, fac[2].slots.filter(Boolean).length, n => { seen = n; });      /* a factory bank */
  assert.equal(seen, f3.length);
  f3.forEach((p, s) => same(p, fac[2].slots[s], who + ": F3 " + s));
  for (let s = 0; s < 128; s++) await A.device.write(io, U(3), s, all[s * 4]);                          /* a whole bank */
  (await A.device.read(io, U(3), 128)).forEach((p, s) => same(p, all[s * 4], who + ": U3 " + s));
  /* changes to it, and to another: read back one by one, as the page does; the rest untouched */
  const star = A.withFav(A.withName(Object.assign({}, all[7], {home: [52, 255, 0, 103]}), "My ~own~ patch, thirty-two long!"), true);
  await A.device.write(io, U(3), 5, star);
  await A.device.clear(io, U(3), 6);
  await A.device.write(io, U(3), 5, star);                                                              /* (twice) */
  await A.device.write(io, U(8), 127, all[9]);
  same(await A.device.readSlot(io, U(3), 5), star, who);
  assert.equal(await A.device.readSlot(io, U(3), 6), null);
  same(await A.device.readSlot(io, U(8), 127), all[9], who);
  (await A.device.read(io, U(3), 128)).forEach((p, s) => same(p, s === 5 ? star : s === 6 ? null : all[s * 4], who + ": U3 after, " + s));
  for (const b of [0, 4, 13]) await assert.rejects(A.device.write(io, b, 0, all[0]), /refused/, who);
  await assert.rejects(A.device.read(io, 13, 128), /refused/, who);
  await A.device.audition(io, all[11]);
  /* nonsense: a wrong sum, a short record, a record of another format */
  const say = b => new Promise(z => { const off = io.listen(d => { const r = M.body(d); if (r) { off(); z(r); } }); io.send(b); });
  const bad = M.msg(M.EMPTY, [U(3), 7]);
  bad[bad.length - 2] ^= 1;
  assert.deepEqual(await say(bad), [M.ACK, M.EMPTY, 0, 0, 1], who);
  assert.equal((await say(M.msg(M.WRITE, [U(3), 7, 1, 2, 3])))[4], 1, who);
  const other = M.pack(all[0]);
  other[0] = 9;
  assert.equal((await say(M.msg(M.WRITE, [U(3), 7, ...M.pack7(other)])))[4], 1, who);
  same(await A.device.readSlot(io, U(3), 7), all[28], who);
  return {all, U, star};
}

(async () => {
  const fac = A.factory(), all = fac.flatMap(b => b.slots).filter(Boolean);
  /* 1. the factory's records, and each patch written as .fxp and read again */
  let k = 0;
  for (const [b, bank] of globalThis.FK_DATA.factory.entries()) {
    const recs = Buffer.from(bank.recs, "base64"), R = globalThis.FK_DATA.rec;
    bank.m.forEach((m, s) => {
      const p = fac[b].slots[s], [back] = A.parseFile("x.fxp", A.serialise(p));
      assert.equal(hex(M.pack(p)).slice(0, R.used * 2), recs.subarray(s * R.used, (s + 1) * R.used).toString("hex"));
      same(back, p, p.name);
      assert.deepEqual([back.m.category, back.m.author, back.m.license], m);
      k++;
    });
  }
  assert.equal(k, all.length);
  /* 2. OB-Xd's files against what OB-Xf's own importer made of them (tools/compare/dump_obxd.cpp) */
  const D = f => new Uint8Array(fs.readFileSync(path.join(__dirname, "data", f)));
  const want = Buffer.from(D("obxd_want.tsv")).toString().trimEnd().split("\n").map(l => l.split("\t")), one = want.pop();
  const xd = A.parseFile("obxd_bank.fxb", D("obxd_bank.fxb"));
  let worst = 0, steps = 0;
  const check = (p, w) => P.forEach((x, i) => {
    const v = +w[2 + i], e = Math.abs(p.v[i] - v);
    if (e > 2e-6) assert.fail(`OB-Xd ${w[1]}: ${x[0]} is ${p.v[i]}, OB-Xf has ${v}`);
    worst = Math.max(worst, e);
    if (p.q[i] !== M.toQ(i, v)) { assert.ok(x[1] === "q" && Math.abs(p.q[i] - M.toQ(i, v)) === 1, x[0]); steps++; }
  });
  assert.equal(xd.length, 44);
  want.forEach((w, i) => { if (/^\s*default\s*$/i.test(w[1])) assert.ok(!(i in xd)); else check(xd[i], w); });
  assert.equal(xd.filter(Boolean).length, 42);
  assert.deepEqual([xd[0].name, xd[2].name, xd[4].name], ['Fat "One" & <Two>', "J?mp", "A Name Much Longer Than The Thir"]);
  check(A.parseFile("obxd_one.fxp", D("obxd_one.fxp"))[0], one);
  same(A.parseFile("x.fxp", A.serialise(xd[0]))[0], xd[0]);
  /* 3. what a file has and the FM-1 has not comes back in the file saved; HOME and the star too */
  const rich = Object.assign({}, xd[5], {home: [1, 255, 255, 2], fav: true, vm: [[0, "Strike", "FilterCutoff", 0.5], [3, "Press", "Osc1Vol", -0.25]], m: {author: 'Å & "B"', license: "CC0", category: "Bells", project: "<x>"}});
  const [r2] = A.parseFile("x.FXP", A.serialise(rich));
  same(r2, rich);
  assert.deepEqual([r2.v, r2.vm, r2.m], [rich.v, rich.vm, rich.m]);
  assert.equal(A.nameOf(r2) && FK.guessCategory(r2.name), "BELLS");
  /* 4. what is not a patch */
  for (const b of [new Uint8Array(0), new TextEncoder().encode("CcnK"), D("obxd_bank.fxb").subarray(0, 3000), new TextEncoder().encode("<a><b></a>"), new TextEncoder().encode("<OB-X/>")])
    assert.equal(A.parseFile("x.fxp", b), null);
  assert.equal(A.parseFile("x.sy1", A.serialise(all[0])), null);
  /* 5. a bank out as a zip and in again */
  const z = await FK.unzip(FK.zip(fac[4].slots.map((p, s) => p && {name: A.fileName(p, s), data: A.serialise(p)}).filter(Boolean)));
  const at = FK.placeByNumber(z.map(e => e.name), 128);
  z.forEach((e, i) => same(A.parseFile(e.name, e.data)[0], fac[4].slots[at[i]]));
  assert.equal(new Set(at).size, 128);

  /* 6. the transfers: the pretend FM-1, then the firmware */
  const mock = A.mock();
  await transfers(mock, "sandbox");
  same(mock.played, all[11]);
  mock.busy = 2;
  await A.device.write(mock, A.deviceBanks[0].id, 0, all[1]);
  let what = "the sandbox";
  if (host) {
    const fw = firmware(path.resolve(host));
    const {U, star} = await transfers(fw, "firmware");
    await fw.expect("edited", 1);                                     /* (the audition: played, not saved) */
    await fw.expect("cutoff", all[11].q[M.AT.FilterCutoff]);
    /* the program's own slot written: it plays the new patch, unless it was edited */
    fw.run("turn PRESET 1"); fw.run("wait 50");                       /* (drops the edit) */
    const pc = (b, s) => { fw.run("midi B0 00 " + b.toString(16)); fw.run("midi C0 " + s.toString(16)); fw.run("wait 60"); };
    pc(U(3), 5);
    await fw.expect("bank", U(3)); await fw.expect("slot", 5); await fw.expect("cutoff", star.q[M.AT.FilterCutoff]);
    const other = all.find(p => p.q[M.AT.FilterCutoff] !== star.q[M.AT.FilterCutoff]);
    await A.device.write(fw, U(3), 5, other);
    await fw.expect("cutoff", star.q[M.AT.FilterCutoff]);
    fw.run("wait 1700");                                              /* kept by itself after a rest, no read needed */
    await fw.expect("cutoff", other.q[M.AT.FilterCutoff]); await fw.expect("edited", 0);
    /* a key held: BUSY until it is let go */
    fw.run("key 5 down 90"); fw.run("wait 100");
    let done = false;
    const w = A.device.write(fw, U(2), 0, all[3]).then(() => { done = true; });
    await new Promise(r => setTimeout(r, 700));
    assert.equal(done, false);
    fw.run("key 5 up"); fw.run("wait 20"); fw.run("tap HOME"); fw.run("press OCT-"); fw.run("press OCT+"); fw.run("release OCT-"); fw.run("release OCT+");
    await w;
    /* power off before it is kept: as it was; written, read back, power off: there */
    fw.run("reboot"); fw.run("wait 1300");
    assert.equal(await A.device.readSlot(fw, U(2), 0), null);
    same(await A.device.readSlot(fw, U(3), 5), other);
    await A.device.write(fw, U(2), 0, all[3]);
    same(await A.device.readSlot(fw, U(2), 0), all[3]);
    fw.run("reboot"); fw.run("wait 1300");
    same(await A.device.readSlot(fw, U(2), 0), all[3]);
    /* a flash that fails is said, and the bank stays */
    fw.run("flash_fail 1");
    await assert.rejects(A.device.write(fw, U(2), 0, all[5]).then(() => A.device.readSlot(fw, U(2), 0)), /flash error/);   /* (the map's save) */
    fw.run("flash_fail 0");
    same(await A.device.readSlot(fw, U(2), 0), all[3]);
    fw.close();
    what += " and the firmware";
  }
  console.log(`library_test: ${k} factory patches there and back; OB-Xd as OB-Xf's importer (within ${worst.toExponential(0)}, ${steps} of ${43 * P.length} values a step apart); transfers with ${what}: ok`);
})().catch(e => { console.error(e); process.exit(1); });
