#!/usr/bin/env node
// Drive OM-Emu's headless player on an arbitrary (stock or patched) expanded E148 main and resource block:
// the firmware's own GUI, key by key, with optional watchpoints over the loaded image.
//   OM_EMU_MODEL=E148 node tools/om5ii_ui_session.mjs OM_EMU_DIR MAIN.bin RES.bin OUT_DIR 'key key ...' [options]
// keys: ok menu up down left right info delete s1 s2 play ... (OM-Emu key ids); quick:KEY presses one and reads 60 ms after
// turn:main+N turns a dial N detents one by one (main+N gives them all at once, and OM-Emu then loses some);
// its release (not 1.2 s); main+N / sub-N turn a dial (soon:main+N is read 0.3 s after it); wait:MS idles;
// hold:KEY:MS holds a key down for MS ms (default 1500) and releases it (a long press, e.g. hold:ok for Reset);
// down:KEY / up:KEY press or release a key alone (300 ms idle after; a --peek between them reads it held);
// tap:X,Y touches the TFT panel at (X, Y) (down, 100 ms, up); drag:X0,Y0,X1,Y1 slides a finger from one to the other in 0.5 s; eye:1 / eye:0 the eye sensor (EVF / TFT, OM-Emu's live switch);
// poke:ADDR=HEX writes guest memory between keys (no step line; e.g. a firmware routine OM-Emu cannot run, stubbed once
// OMKit's core has checked its bytes at its start);
// call:ADDR,MASK,SIZE calls a firmware function without arguments (hex ADDR; MASK and SIZE of its ret, hex and decimal), then
// idles 1.2 s as a key does;
// T+ / T- switch a PRE module's tracing (tools/dev/calls.mjs, trace.mjs) on and off between keys.
// --ready     publish all ten section-completion bits (0xa26e2694) after the start; OM-Emu does not run E148's loader
// --watch     log every store into the loaded main image (both aliases) and every access to the state handle word
// --peek=ADDR:LEN  print guest memory after each step (@ADDR,OFF,..: through pointers, see `at`)
// --strip     Studio's strip (omkit3/modules/cadcolor/stripkeys.h, sk_probe): after each step one line `STRIP {...}` with where the
//             keys are (on:KIND,IDX[,SECTOR] and slide:ROW,PICK,PERCENT touch what it drew, listed as AREAS), and the frame it draws as NN-token.bin (tools/shelf/editor-canvas.js replays it)
// --json      print one JSON summary line at the end: image stores, handle accesses, steps, state block, cells
// --card=DIR  write DIR's files to the emulated card through the firmware's own file layer (C:\...)
// --peekP     print the heap state block's fields after each step
// --cells=ID:N  read N setting cells (part 1) from ID through the firmware's reader, into the JSON summary
// --gap=LO-HI log every access to a memory range (both aliases); --scan=LO-HI:VALUE list words equal to VALUE
// PRE / POST: optional modules called before keys / after keys; thrown assertions fail the session.
// --status    print the file layer's drive status
// --loader=START,LO,HI  the card-only base (firmware/om5ii/loader.s): start its loader task at START (ldr_start) as
//             FastEndCb does (OM-Emu does not run FastEndCb), the medium mounted unless OM5_UNMOUNTED=1, and with
//             --ready idle until it ends. LO..HI is its engine (ldr2_lo..ldr2_hi): with --watch, the engine's stores
//             through the uncached alias inside its own patch table (read back from the loader's buffer) are its
//             install and are counted apart (JSON install_stores); every other image store stays in image_stores.
//             OM-Emu faults on the data-cache drop 0x608442e6 (a sub-CPU command), so it is made a bare return.
//             Implied when MAIN.bin is BUILD/decoded/0100.bin of a base build (BUILD/assembly/base/patch.elf names the
//             three symbols): every runner then runs base + card as the camera does. --no-loader turns that off.
//             With it, BUILD/card/OM5MOD/CADUCEUS.BIN (tools/mkcardblock.py) is written to the card too, unless the
//             --card folder has its own or OM5_NO_CARD=1, and then OM5MOD/GPU.TXT '0' unless the folder has a switch.
// A PNG of the composite is written per step (channel order is the compositor's, not display RGB).
// This is bounded emulation: no ISP, no C3D wheel, no real loader, cache or second CPU. Not a camera test.
import fs from 'node:fs'; import path from 'node:path'; import zlib from 'node:zlib';
import { createHash } from 'node:crypto'; import { pathToFileURL } from 'node:url'; import { execFileSync } from 'node:child_process';
const [emu, mainP, resP, outDir, script, ...opts] = process.argv.slice(2);
const J = pathToFileURL(path.resolve(emu, 'emu')).href;
const baseDir = path.resolve(path.dirname(mainP), '..');      // a base build: BUILD/decoded/0100.bin
if (!opts.some((o) => o.startsWith('--loader=')) && !opts.includes('--no-loader') && path.basename(mainP) === '0100.bin'
    && fs.existsSync(path.join(baseDir, 'assembly/base/patch.elf'))) {
  const nm = execFileSync('mn10300-elf-nm', [path.join(baseDir, 'assembly/base/patch.elf')], { encoding: 'utf8' });
  const sym = (n) => nm.split('\n').find((l) => l.endsWith(' ' + n))?.split(' ')[0];
  opts.push(`--loader=${sym('ldr_start')},${sym('ldr2_lo')},${sym('ldr2_hi')}`);
  const own = path.join(baseDir, 'card/OM5MOD/CADUCEUS.BIN');
  if (process.env.OM5_NO_CARD !== '1' && fs.existsSync(own)) opts.push('--card-file=OM5MOD\\CADUCEUS.BIN=' + own);
}
const { expandImage } = await import(J + '/src/fw/expand.mjs');
const { Player } = await import(J + '/src/lab/player.mjs');
const { PLAYER_PARSER } = await import(J + '/scenarios/session_replay.mjs');
fs.mkdirSync(outDir, { recursive: true });
const rom = expandImage(new Uint8Array(fs.readFileSync(mainP)));
const resBlock = new Uint8Array(fs.readFileSync(resP));
const env = { rom, resBlock, createHash, deflate: (b, l) => new Uint8Array(zlib.deflateSync(b, { level: l })), inflate: (b) => new Uint8Array(zlib.inflateSync(b)) };
const pl = new Player({ ...PLAYER_PARSER, no_browser: true, idle: 'off', a15: 'on', out: outDir, no_wait_on_error: true, device: 'tft' }, { ...env, wallClock: () => performance.now() / 1000 });
pl.open_session();
const s = pl.session, lab = s.lab;
globalThis.__s = s;
const crc = (() => { const t = new Int32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c; } return (b) => { let c = -1; for (const x of b) c = t[(c ^ x) & 255] ^ (c >>> 8); return (c ^ -1) >>> 0; }; })();
function png(w, h, rgba, file) {
  const raw = Buffer.alloc((w * 4 + 1) * h);
  for (let y = 0; y < h; y++) { raw[y * (w * 4 + 1)] = 0; Buffer.from(rgba.buffer, rgba.byteOffset + y * w * 4, w * 4).copy(raw, y * (w * 4 + 1) + 1); for (let x = 0; x < w; x++) raw[y * (w * 4 + 1) + 4 + x * 4] = 255; }
  const chunk = (t, d) => { const b = Buffer.alloc(12 + d.length); b.writeUInt32BE(d.length); b.write(t, 4); d.copy(b, 8); b.writeUInt32BE(crc(b.subarray(4, 8 + d.length)), 8 + d.length); return b; };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w); ih.writeUInt32BE(h, 4); ih[8] = 8; ih[9] = 6;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}
let n = 0; const log = [];
const STRIP = ['magic', 'magic2', 'seq', 'visit', 'kind', 'place', 'rail', 'fold', 'sub', 'tool', 'view', 'row', 'pick', 'param', 'value', 'item', 'grid', 'choice',
  'dirty', 'sheet', 'letter', 'can', 'now', 'copies', 'message', 'frame', 'bytes', 'home', 'homeMono', 'palette', 'job', 'hits', 'nhits', 'film',
  'photo', 'photoNum', 'photoSeen', 'iso', 'isoYours', 'adds', 'hide'];
let stripAt = 0;
const HITS = ['none', 'picture', 'rail', 'view', 'sector', 'ctl', 'bar', 'grid', 'item', 'key', 'wheel', 'act', 'home'];
// on:KIND,IDX[,SECTOR] (rail,3 - item,2,1 - picture,0) taps the middle of an area the strip drew; slide:ROW,PICK,PERCENT drags that slider there (PICK -1: the row has one; the rear dial's own sliders, on Detail, are not found). The area by name, so
// that a test does not depend on where a control is drawn. roll:KIND,IDX[,SECTOR]: the same with a finger that moves 14 pixels while it is down (D435)
const stripAreas = () => {
  if (!stripAt) throw new Error('on:/slide: need --strip and an open Studio');
  const w = Buffer.from(M.dbgRead(stripAt + 4 * STRIP.indexOf('hits'), 8)), h = Buffer.from(M.dbgRead(w.readUInt32LE(0), 52 * w.readUInt32LE(4))), all = [];
  for (let o = 0; o < h.length; o += 52) all.push({ kind: HITS[h.readInt32LE(o + 8)], idx: h.readInt32LE(o + 12), p: h.readInt32LE(o + 16), sector: h.readInt32LE(o + 20), x: h.readInt16LE(o), y: h.readInt16LE(o + 2),
    w: h.readInt16LE(o + 4), h: h.readInt16LE(o + 6), bx: h.readInt32LE(o + 24), bw: h.readInt32LE(o + 28), r: h.readInt32LE(o + 32) });
  return all;
};
const areaText = () => stripAreas().map((a) => `${a.kind},${a.idx}${a.sector < 0 ? '' : ',' + a.sector}`).join(' ');
const stripArea = (kind, idx, sector) => {                   // the topmost, as the module looks (studio_hit)
  const a = stripAreas().reverse().find((h) => h.kind === kind && h.idx === idx && (kind !== 'bar' || h.p < 0) && (!(sector >= 0) || h.sector === sector));
  if (!a) throw new Error(`the strip shows no ${kind},${idx}${sector >= 0 ? ',' + sector : ''}; it shows: ${areaText()}`);
  return a;
};
const strip = (name) => {                                    // the record is found once: its two magic words, in the modules' arena
  if (!opts.includes('--strip')) return;
  if (!stripAt) {
    const lo = 0xa3000000, b = Buffer.from(M.dbgRead(lo, 0x1000000));
    for (let o = b.indexOf('STRPUI01'); o >= 0 && !stripAt; o = b.indexOf('STRPUI01', o + 1)) if (!(o & 3) && b.readUInt32LE(o + 8) > 0 && b.readUInt32LE(o + 8) < 1e6) stripAt = lo + o;
    if (!stripAt) { console.log('STRIP null'); return; }
  }
  const b = Buffer.from(M.dbgRead(stripAt, 4 * STRIP.length)), r = {};
  STRIP.forEach((k, i) => { if (i > 1) r[k] = b.readInt32LE(4 * i); });
  const m = r.message >>> 0, f = r.frame >>> 0; r.message = m ? Buffer.from(M.dbgRead(m, 64)).toString('latin1').split('\0')[0] : '';
  delete r.frame; delete r.hits;
  if (r.visit && f && r.bytes > 64 && r.bytes < 98304) fs.writeFileSync(path.join(outDir, `${String(n).padStart(2, '0')}-${name}.bin`), M.dbgRead(f, r.bytes));
  console.log('STRIP ' + JSON.stringify(r));
  if (r.visit && r.bytes > 64) console.log('AREAS ' + areaText());
};
const shot = (name) => { try { const [w, h, raw] = s.frame('boundary', true); const f = path.join(outDir, `${String(n).padStart(2, '0')}-${name}.png`); png(w, h, raw, f); return createHash('sha256').update(raw).digest('hex').slice(0, 12); } catch (e) { return 'frame error: ' + e.message.split('\n')[0].slice(0, 160); } };
const st = () => `0x${lab.state().toString(16)} ${lab.state_names.get(lab.state()) ?? '?'}`;
const press = (k) => { s.key(k, 'down'); s.camapp.pump(); s.idle_slice(lab.lab_time() + 150e6); s.key(k, 'up'); s.camapp.pump(); s.idle_slice(lab.lab_time() + 1200e6); };
const hex = (v) => '0x' + (v >>> 0).toString(16);

const M = lab.sim?.m ?? lab.m; const hits = new Map(); const handle = new Map(); let sample = null; let loader = null;
const installs = []; const SETTLE = 3000;   // the loader engine's uncached stores, classified against its table once it has ended
if (opts.includes('--watch')) {
  // every store into the loaded main image, through either alias (the image is 0x17c0000 bytes at 0x60021020)
  M.setWatchpoints([{ id: 1, lo: 0x60021020, hi: 0x617e1020, kind: 2, stop: false }, { id: 2, lo: 0xa0021020, hi: 0xa17e1020, kind: 2, stop: false }, { id: 3, lo: 0x6218c2fe, hi: 0x6218c300, kind: 3, stop: false }, { id: 4, lo: 0xa218c2fe, hi: 0xa218c300, kind: 3, stop: false }],
    { onLog: (r) => { sample ??= r; if (r.id >= 3) { const k2 = hex(r.pc) + ' ' + r.dir; handle.set(k2, (handle.get(k2) ?? 0) + 1); return; } const pc = (r.pc ?? 0) >>> 0, ad = (r.addr ?? r.address ?? 0) >>> 0;
      if (loader && pc >= loader.lo && pc < loader.hi && ad >= 0xa0021020) { installs.push(ad); return; }
      const k = hex(pc) + ' -> ' + hex(ad); hits.set(k, (hits.get(k) ?? 0) + 1); } });
}
const peeks = opts.filter((o) => o.startsWith('--peek=')).map((o) => o.slice(7).split(':'));
// --peek=@ADDR,OFF,..:LEN follows pointers: ADDR, then for each OFF the word read there plus OFF (0 - a null pointer)
const at = (a) => { if (!a.startsWith('@')) return parseInt(a, 16); const [p0, ...offs] = a.slice(1).split(',');
  let p = parseInt(p0, 16); for (const o of offs) { const w = Buffer.from(M.dbgRead(p, 4)).readUInt32LE(); if (!w) return 0; p = w + parseInt(o, 16); } return p; };
const peek = () => peeks.length ? ' peek ' + peeks.map(([a, n]) => { const p = at(a); return a + '=' + (p ? Buffer.from(M.dbgRead(p, Number(n ?? 4))).toString('hex') : 'null'); }).join(' ') : '';
const gapOpt = opts.find((o) => o.startsWith('--gap='));
const gapHits = new Map();
if (gapOpt) { const [lo, hi] = gapOpt.slice(6).split('-').map((x) => parseInt(x, 16));
  M.setWatchpoints([{ id: 9, lo, hi, kind: 3, stop: false }, { id: 10, lo: lo + 0x40000000, hi: hi + 0x40000000, kind: 3, stop: false }],
    { onLog: (r) => { const k = hex(r.pc) + ' ' + r.dir + ' ' + hex(r.addr & ~0xfff); gapHits.set(k, (gapHits.get(k) ?? 0) + 1); } }); }
const peekP = () => { if (!opts.includes('--peekP')) return ''; const h = Buffer.from(M.dbgRead(0x6218c2fe, 2)).readUInt16LE(); if (!h) return ' P=none'; const P = 0xa1e27d80 - 1 + h; const b = Buffer.from(M.dbgRead(P, 80)); const lib = b.readUInt32LE(68); return ` P=${hex(P)} axis=${b[0]} busy=${b[12]} films=${b[64]} n=${b[65]} busy=${b[66]} fwd=${b[67]} tag=${Buffer.from(M.dbgRead(P+152,4)).toString()}`; };
const cellsOpt = opts.find((o) => o.startsWith('--cells='));
const readCells = async () => { if (!cellsOpt) return null; const { disasm } = await import(J + '/src/lab/hle.mjs'); const [id, count] = cellsOpt.slice(8).split(':').map(Number); const out = [];
  for (let k = 0; k < count; k++) out.push(lab.call(disasm(0x602f50f8), { d0: id + k, d1: 1 }, null, [0x80, 8], 200000).d0 >>> 0); return out; };
const report = (tag) => { if (!opts.includes('--watch')) return; console.log(`  [image stores so far @${tag}] ${hits.size ? [...hits].map(([k, v]) => k + ' x' + v).join('; ') : 'none'}`); };
try {
  s.idle_slice(lab.lab_time() + 1500e6);
  if (opts.includes('--status')) { const { runtime } = await import(J + '/src/lab/hle.mjs'); const f = s.storage.f; console.log('status fn ' + hex(runtime(f.status)) + ' word ' + hex(s.storage.status_word()) + ' fileif ' + JSON.stringify(Object.fromEntries(Object.entries(f.fileif).map(([k, v]) => [k, hex(runtime(v))])))); }
  const cardOpt = opts.find((o) => o.startsWith('--card='));
  const extra = opts.filter((o) => o.startsWith('--card-file=')).map((o) => o.slice(12).split('='));
  if (cardOpt || extra.length) {   // files written through the firmware's own file layer (FAT on the emulated SD card)
    const st = s.storage, c = st.f.fileif, written = new Set(), dirs = new Set();
    const put = (r, bytes) => {
      const fp = st.fileif(c.open, [st.cstr('C:\\' + r), st.cstr('wb')], 'fopen');
      if (!fp) throw new Error('card: fopen ' + r);
      const n2 = st.fileif(c.write, [lab.alloc(bytes, 64), 1, bytes.length, fp], 'fwrite');
      const rc = st.fileif(c.close, [fp], 'fclose');
      written.add(r.toUpperCase());
      console.log(`card: C:\\${r} ${n2}/${bytes.length} bytes, close ${rc}`);
    };
    const mkdir = (r) => { if (!dirs.has(r.toUpperCase())) { st.fileif(c.mkdir, [st.cstr('C:\\' + r)], 'mkdir'); dirs.add(r.toUpperCase()); } };
    const walk = (d, rel) => { for (const e of fs.readdirSync(d, { withFileTypes: true })) {
      const p = path.join(d, e.name), r = rel ? rel + '\\' + e.name : e.name;
      if (e.isDirectory()) { mkdir(r); walk(p, r); continue; }
      // the firmware makes no long names (OMKit's omk_drv.h, drv_fopen_long): of FILMLOOK's presets only the 8.3 ones go on
      if (/^OMKIT\\FILMLOOK\\/i.test(r) && !/^[^.]{1,8}\.[^.]{0,3}$/.test(e.name)) { console.log(`card: C:\\${r} left out, a long name`); continue; }
      put(r, new Uint8Array(fs.readFileSync(p)));
    } };
    if (cardOpt) walk(cardOpt.slice(7), '');
    let own = false;
    for (const [r, file] of extra) {   // the base build's card file, unless the folder had its own
      if (written.has(r.toUpperCase())) continue;
      r.split('\\').slice(0, -1).reduce((acc, part) => { const d = acc ? acc + '\\' + part : part; mkdir(d); return d; }, '');
      put(r, new Uint8Array(fs.readFileSync(file)));
      own = true;
    }
    // with the build's card file, the CPU drawings unless the folder has a GPU switch: OM-Emu writes no frame while
    // the GPU background is on (dev14's default); tests/card_block.py card_for does the same
    if (own && !written.has('OM5MOD\\GPU.TXT') && !written.has('OM5MOD\\GPU.ON')) put('OM5MOD\\GPU.TXT', new Uint8Array([0x30]));
  }
  if (opts.includes('--ready')) (lab.sim?.m ?? lab.m).dbgWrite(0xa26e2694, new Uint8Array([0xff, 0x03, 0, 0]));
  const ldrOpt = opts.find((o) => o.startsWith('--loader='));
  if (ldrOpt) {
    const [start, lo, hi] = ldrOpt.slice(9).split(',').map((x) => parseInt(x, 16));
    loader = { lo, hi, diag: null };
    if (process.env.OM5_UNMOUNTED !== '1') M.dbgWrite(0x61e43b88, new Uint8Array([0, 0xf0, 0, 0]));
    M.dbgWrite(0x608442e6, new Uint8Array([0xdf, 0xf0, 0x1c]));      // ret [d2,d3,a2,a3],28
    M.dbgWrite(0xa377ff08, new Uint8Array(4));
    const { disasm } = await import(J + '/src/lab/hle.mjs');
    const tid = lab.call(disasm(start), {}, null, [0, 16], 400000).d0 >>> 0;
    const t = lab.nk.tasks().get(tid);         // OM-Emu runs only the tasks its lab allows: allow the loader's
    if (t) lab.lt.allow.add(t[0]);
    loader.tid = tid;
  }
  // --ready: settle SETTLE ms, loader or not, so that a session and its stock baseline (the same options on a stock
  // image) idle the same emulated time: stock's own periodic image stores (0x60d52ed0, about 5 a second) then match.
  // The loader installs within it (OM-Emu: about 0.3 s); one that waits longer (no medium) goes on during the keys.
  if (opts.includes('--ready')) {
    const t0 = lab.lab_time();
    for (let k = 0; k < SETTLE / 100; k++) {
      s.idle_slice(t0 + (k + 1) * 100e6);
      if (loader && loader.diag === null && Buffer.from(M.dbgRead(0xa377ff08, 4)).readUInt32LE()) {
        loader.diag = Buffer.from(M.dbgRead(0xa377ff08, 4)).readUInt32LE(); loader.ms = (k + 1) * 100;
      }
    }
  }
  if (loader) console.log(`loader: task ${loader.tid}, diag ${loader.diag} after ${loader.ms ?? '-'} ms (13 installed, 14 done; else nothing written; null: still running)`);
  { const { disasm } = await import(J + '/src/lab/hle.mjs'); globalThis.__call = (a, r, f) => lab.call(disasm(a), r, null, f ?? [0x80, 8], 400000); globalThis.__M = M; globalThis.__lab = lab; }
  if (process.env.PRE) await (await import(pathToFileURL(path.resolve(process.env.PRE)).href)).default(globalThis);
  console.log(`start: ${st()} ${shot('start')}`); n++;
  for (const step of script.split(/\s+/).filter(Boolean)) {
    let tok = step;
    const roll = tok.startsWith('roll:'); if (roll) tok = 'on:' + tok.slice(5);
    if (tok.startsWith('on:')) { const [k, i, z] = tok.slice(3).split(','); const a = stripArea(k, Number(i), z === undefined ? undefined : Number(z)); tok = `tap:${a.x + (a.w >> 1)},${a.y + (a.h >> 1)}`; }
    if (roll) tok = tok.replace(/^tap:(\d+),(\d+)$/, (m, x, y) => `drag:${x},${y},${Number(x) + 14},${Number(y) + 6}`);
    if (tok.startsWith('slide:')) { const [i, z, pc] = tok.slice(6).split(',').map(Number); const a = stripArea('bar', i, z), up = a.r < 0;
      const cx = up ? a.x + (a.w >> 1) : a.bx + (a.bw >> 1), cy = up ? a.bx + (a.bw >> 1) : a.y + (a.h >> 1);
      tok = up ? `drag:${cx},${cy},${cx},${Math.round(a.bx + a.bw * (1 - pc / 100))}` : `drag:${cx},${cy},${Math.round(a.bx + a.bw * pc / 100)},${cy}`; }
    if (tok === 'T+' || tok === 'T-') { (globalThis.__trace ??= {}).on = tok === 'T+'; console.log('TRACE ' + tok); continue; }
    if (tok.startsWith('wait:')) { s.idle_slice(lab.lab_time() + Number(tok.slice(5)) * 1e6); }
    else if (tok.startsWith('hold:')) { const [, k, ms] = tok.split(':'); s.key(k, 'down'); s.camapp.pump(); s.idle_slice(lab.lab_time() + Number(ms ?? 1500) * 1e6); s.key(k, 'up'); s.camapp.pump(); s.idle_slice(lab.lab_time() + 1200e6); }
    else if (/^(down|up):/.test(tok)) { const [d, k] = tok.split(':'); s.key(k, d); s.camapp.pump(); s.idle_slice(lab.lab_time() + 300e6); }
    else if (tok.startsWith('tap:')) { const [x, y] = tok.slice(4).split(',').map(Number); s.touch('down', x, y); s.idle_slice(lab.lab_time() + 100e6); s.touch('up', x, y); s.camapp.pump(); s.idle_slice(lab.lab_time() + 1200e6); }
    else if (/^soon:(main|sub)[+-]\d+$/.test(tok)) { const m = tok.match(/(main|sub)([+-]\d+)$/); s.dial_input(m[1], Number(m[2])); s.camapp.pump(); s.idle_slice(lab.lab_time() + 300e6); }   // read 0.3 s after the detent
    else if (tok.startsWith('drag:')) { const [x0, y0, x1, y1] = tok.slice(5).split(',').map(Number); s.touch('down', x0, y0); s.idle_slice(lab.lab_time() + 100e6);
      for (let k = 1; k <= 8; k++) { s.touch('move', Math.round(x0 + (x1 - x0) * k / 8), Math.round(y0 + (y1 - y0) * k / 8)); s.idle_slice(lab.lab_time() + 60e6); }
      s.touch('up', x1, y1); s.camapp.pump(); s.idle_slice(lab.lab_time() + 1200e6); }
    else if (tok.startsWith('call:')) { const [a, m, z] = tok.slice(5).split(','); globalThis.__call(parseInt(a, 16), {}, [parseInt(m ?? '0', 16), Number(z ?? 4)]); s.camapp.pump(); s.idle_slice(lab.lab_time() + 1200e6); }
    else if (tok.startsWith('poke:')) { const [a, hx] = tok.slice(5).split('='); M.dbgWrite(parseInt(a, 16), Uint8Array.from(Buffer.from(hx, 'hex'))); console.log(`${tok}: written`); continue; }
    else if (tok.startsWith('set:')) { const [i, v] = tok.slice(4).split('=').map(Number); globalThis.__call(0x602cfd76, { d0: i, d1: v }, [0, 4]);   // a setting (decimal) by the settings server, as the menu stores it
      console.log(`${tok}: written`); continue; }
    else if (tok.startsWith('quick:')) { const k = tok.slice(6); s.key(k, 'down'); s.camapp.pump(); s.idle_slice(lab.lab_time() + 150e6); s.key(k, 'up'); s.camapp.pump(); s.idle_slice(lab.lab_time() + 60e6); }
    else if (/^eye:[01]$/.test(tok)) { s.display_input('eye', Number(tok.slice(4))); s.camapp.pump(); s.idle_slice(lab.lab_time() + 1200e6); }
    else if (/^turn:(main|sub)[+-]\d+$/.test(tok)) { const m = tok.match(/(main|sub)([+-])(\d+)$/);   // one detent at a time: OM-Emu loses detents of a larger turn
      for (let k = 0; k < Number(m[3]); k++) { s.dial_input(m[1], m[2] === '+' ? 1 : -1); s.camapp.pump(); s.idle_slice(lab.lab_time() + 150e6); }
      s.idle_slice(lab.lab_time() + 1100e6); }
    else if (/^(main|sub)[+-]\d+$/.test(tok)) { const m = tok.match(/^(main|sub)([+-]\d+)$/); s.dial_input(m[1], Number(m[2])); s.camapp.pump(); s.idle_slice(lab.lab_time() + 1200e6); }
    else press(tok);
    { const line = `${tok}: ${st()} ${shot(tok.replace(':', '_'))}${peek()}${peekP()}`; log.push(line); console.log(line); } strip(tok.replaceAll(':', '_')); n++; report(tok);
  }
  if (process.env.POST) await (await import(pathToFileURL(path.resolve(process.env.POST)).href)).default(globalThis);
if (opts.includes('--watch')) console.log('  [handle word accesses by pc] ' + ([...handle].map(([k, v]) => k + ' x' + v).join('; ') || 'none'));
  if (sample) console.log('  sample watch record: ' + JSON.stringify(sample));
const scanOpt = opts.find((o) => o.startsWith('--scan='));
  if (scanOpt) { const [range, val] = scanOpt.slice(7).split(':'); const [lo, hi] = range.split('-').map((x) => parseInt(x, 16)); const want = parseInt(val, 16) >>> 0; const found = [];
    const buf = Buffer.from(M.dbgRead(lo, hi - lo)); for (let o = 0; o + 4 <= buf.length; o += 4) if (buf.readUInt32LE(o) === want) found.push(hex(lo + o));
    console.log('  [scan] ' + found.slice(0, 60).join(' ')); }
  if (loader && installs.length) {   // every engine store must be a table byte, through the uncached alias
    const b = Buffer.from(M.dbgRead(0xa3600000, 64)), n = b.readUInt32LE(36), hlen = b.readUInt32LE(12);
    const t = Buffer.from(M.dbgRead(0xa3600000, hlen)), spans = [];
    for (let at = 64, k = 0; k < n; k++) { const a = t.readUInt32LE(at), len = t.readUInt16LE(at + 4); spans.push([a + 0x40000000, a + 0x40000000 + len]); at = (at + 8 + 2 * len + 3) & ~3; }
    for (const ad of installs) if (!spans.some(([x, y]) => ad >= x && ad < y)) { const k = hex(loader.lo) + '.. -> ' + hex(ad) + ' (engine, outside its table)'; hits.set(k, (hits.get(k) ?? 0) + 1); }
  }
  if (opts.includes('--json')) { const h = Buffer.from(M.dbgRead(0x6218c2fe, 2)).readUInt16LE(); let state = null;
    if (h) { const P = 0xa1e27d80 - 1 + h, b = Buffer.from(M.dbgRead(P, 80)); state = { axis: b[0], busy: b[12], cad_state: b[64], count: b[65], lib: b.readUInt32LE(68), slots: [...b.subarray(72, 80)] }; }
    console.log('JSON ' + JSON.stringify({ loader: loader && { diag: loader.diag }, install_stores: installs.length, image_stores: [...hits], handle: [...handle], steps: log, final_state: state, cells: await readCells() })); }
  if (gapOpt) console.log('  [gap accesses] ' + ([...gapHits].slice(0, 40).map(([k, v]) => k + ' x' + v).join('; ') || 'none'));
} catch (e) { console.log('STOP: ' + String(e.stack ?? e).split('\n').slice(0, 12).join('\n')); process.exitCode = 1; }
