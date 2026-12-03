#!/usr/bin/env node
// Which bytes that Caduceus edits does STOCK E148 1.1 execute or read, and when: during OM-Emu's bring-up
// (reset to the shooting screen), in the 1.5 s settle after it, and in a short UI session afterwards.
// Research scratch for research/OM5II-CARD-ONLY-LOADER; emulator only (no real section loader, no ISP, no CPU 1).
// Sites: every range and data edit of component 0x100 in PATCH.json (their stock bytes), plus a few stock routines.
// Exec counts: an instruction starting inside a site ("exec") or up to 6 bytes before it ("near": may cover an
// immediate edit). Reads: data watchpoints on both aliases. Results: OUT_DIR/boottrace.json.
//   OM_EMU_MODEL=E148 node tools/dev/boottrace.mjs OM_EMU_DIR STOCK_0100.bin STOCK_0101.bin PATCH.json OUT_DIR 'keys'
// research/OM5II-CARD-ONLY-LOADER-2026-12-03.md
import fs from 'node:fs'; import path from 'node:path'; import zlib from 'node:zlib';
import { createHash } from 'node:crypto'; import { pathToFileURL } from 'node:url';
const [emu, mainP, resP, sitesP, outDir, script] = process.argv.slice(2);
const J = pathToFileURL(path.resolve(emu, 'emu')).href;
const { expandImage } = await import(J + '/src/fw/expand.mjs');
const { Player } = await import(J + '/src/lab/player.mjs');
const { PlaySession } = await import(J + '/src/lab/play.mjs');
const { PLAYER_PARSER } = await import(J + '/scenarios/session_replay.mjs');
fs.mkdirSync(outDir, { recursive: true });
const spec = JSON.parse(fs.readFileSync(sitesP, 'utf8')), sites = [];
for (const r of spec.ranges) if (r.component === '0x100') sites.push({ name: r.name, lo: parseInt(r.address, 16), n: r.bytes });
for (const e of spec.data_edits) if (e.component === '0x100' && !sites.some((x) => x.name === e.name))
  sites.push({ name: e.name, lo: parseInt(e.address, 16), n: e.after.length / 2 });
for (const [name, lo] of [['FastEndCb', 0x601b1362], ['avail_reset_602df14f', 0x602df14f], ['avail_lookup_602ddb79', 0x602ddb79],
  ['mode_change_602d34ee', 0x602d34ee], ['pm_refresh_602e082f', 0x602e082f], ['pm_refresh_tbl_602e00bf', 0x602e00bf],
  ['slot_list_602e0f40', 0x602e0f40], ['cm_reset_602db10e', 0x602db10e], ['stock_commit_602d19b1', 0x602d19b1],
  ['desc_find_602e1edb', 0x602e1edb], ['section_loader_60046418', 0x60046418]]) sites.push({ name: 'STOCK:' + name, lo, n: 1 });
const BASE = 0x60021020, SIZE = 0x17c0000;
const owner = new Int16Array(SIZE).fill(-1);          // byte -> site index (exact)
const near = new Int16Array(SIZE).fill(-1);           // up to 6 bytes before a site (an instruction that may cover it)
sites.forEach((s, i) => { for (let k = 0; k < s.n; k++) owner[s.lo - BASE + k] = i; for (let k = 1; k <= 6; k++) if (owner[s.lo - BASE - k] < 0) near[s.lo - BASE - k] = i; });
let phase = 'reset';
const hits = sites.map(() => ({}));                   // phase -> {exec, near, read, first_ns}
let lab = null, M = null;
const note = (i, kind) => { const h = hits[i][phase] ??= { exec: 0, near: 0, read: 0, first_ns: null };
  h[kind]++; if (h.first_ns === null) h.first_ns = lab ? Number(lab.lab_time()) : null; };
const orig = PlaySession.prototype.lab_created;
PlaySession.prototype.lab_created = function (l) {
  orig.call(this, l); lab = l; M = l.sim?.m ?? l.m;
  M.setExecTrace((pc) => { const o = (pc >>> 0) - BASE; if (o < 0 || o >= SIZE) return;
    if (owner[o] >= 0) note(owner[o], 'exec'); else if (near[o] >= 0) note(near[o], 'near'); });
  const ws = []; sites.forEach((s, i) => { ws.push({ id: 2 * i, lo: s.lo, hi: s.lo + s.n, kind: 1, stop: false }, { id: 2 * i + 1, lo: s.lo + 0x40000000, hi: s.lo + 0x40000000 + s.n, kind: 1, stop: false }); });
  M.setWatchpoints(ws, { onLog: (r) => note(r.id >> 1, 'read') });
  phase = 'bringup';
};
const env0 = { rom: expandImage(new Uint8Array(fs.readFileSync(mainP))), resBlock: new Uint8Array(fs.readFileSync(resP)), createHash,
  deflate: (b, l) => new Uint8Array(zlib.deflateSync(b, { level: l })), inflate: (b) => new Uint8Array(zlib.inflateSync(b)) };
const pl = new Player({ ...PLAYER_PARSER, no_browser: true, idle: 'off', a15: 'on', out: outDir, no_wait_on_error: true, device: 'tft' }, { ...env0, wallClock: () => performance.now() / 1000 });
const t = {};
pl.open_session();
const s = pl.session; t.bringup_end_ns = Number(s.lab.lab_time());
t.state_after_bringup = '0x' + s.lab.state().toString(16) + ' ' + (s.lab.state_names.get(s.lab.state()) ?? '?');
phase = 'settle'; s.idle_slice(s.lab.lab_time() + 1500e6); t.settle_end_ns = Number(s.lab.lab_time());
phase = 'session';
const press = (k) => { s.key(k, 'down'); s.camapp.pump(); s.idle_slice(s.lab.lab_time() + 150e6); s.key(k, 'up'); s.camapp.pump(); s.idle_slice(s.lab.lab_time() + 1200e6); };
for (const tok of (script ?? '').split(/\s+/).filter(Boolean)) {
  try { if (tok.startsWith('wait:')) s.idle_slice(s.lab.lab_time() + Number(tok.slice(5)) * 1e6); else press(tok); }
  catch (e) { t.stop = tok + ': ' + String(e.message).slice(0, 200); break; }
}
t.session_end_ns = Number(s.lab.lab_time());
const rows = sites.map((x, i) => ({ name: x.name, addr: '0x' + x.lo.toString(16), bytes: x.n, ...hits[i] }));
fs.writeFileSync(path.join(outDir, 'boottrace.json'), JSON.stringify({ emulator_only: true, times: t, rows }, null, 1));
console.log(JSON.stringify(t));
for (const r of rows) { const p = ['bringup', 'settle', 'session'].filter((k) => r[k]).map((k) => `${k}(x${r[k].exec} n${r[k].near} r${r[k].read} @${(r[k].first_ns / 1e6).toFixed(0)}ms)`);
  console.log(`${r.name.padEnd(28)} ${r.addr} ${p.join(' ') || '-'}`); }
