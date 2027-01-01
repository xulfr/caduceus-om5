// core.photo's tables (drv_photo_tables, core patches 0057 and 0087) in OM-Emu: the core of a built debug card asks the firmware's own
// builders, and the answers are compared with what the camera's documentation and its own tables say. No picture is made.
//
//   node omkit/emu/photo_tables.mjs EMU BUILD NEW_DIR
//
// EMU: OM-Emu with E148's firmware; BUILD: omkit3/build.py's output. Not a camera result.
import fs from 'node:fs';
import { execFileSync } from 'node:child_process';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const [emu, build, out] = process.argv.slice(2, 5).map((p) => path.resolve(p));
fs.mkdirSync(out);
const { openSession } = await import(pathToFileURL(path.join(emu, 'emu/host/session.mjs')));
const map = fs.readFileSync(path.join(build, 'OMKit/build/debug/core.map'), 'latin1');
const at = /0x0*([0-9a-f]{8})\s+_?drv_photo_tables\b/.exec(map);
if (!at) throw new Error('core.map has no drv_photo_tables');
const blank = path.join(out, 'blank.omsd');
process.chdir(emu);
execFileSync('node', ['emu/bin/card.mjs', 'new', blank, '--model', 'E148']);
// the loader's patch laid over the main code block here: not every OM-Emu reads OMKit's patch.json
const loader = JSON.parse(fs.readFileSync(path.join(build, 'OMKit/release/platforms/om5m2/fw1100/patch.json'), 'utf8')).components.find((c) => c.name === 'main');
const main = fs.readdirSync('unpacked/E148').map((f) => path.join('unpacked/E148', f)).find((f) => fs.statSync(f).size === loader.payload_size);
const code = fs.readFileSync(main);
for (const e of loader.edits) Buffer.from(e.bytes.join('').replace(/\s/g, ''), 'hex').copy(code, Number(e.offset));
fs.writeFileSync(path.join(out, 'main.bin'), code);
const s = await openSession({ model: 'E148', main: path.join(out, 'main.bin'),
  card: blank, cardPut: [`OMKIT/CORE.BIN=${path.join(build, 'card-camera-debug/OMKIT/CORE.BIN')}`], nand: 'bin', modCode: ['0x6345a000-0x6375a000'], out });
const step = (t) => { const r = s.step(t); if (!r.ok) throw new Error(`${t}: ${JSON.stringify(r).slice(0, 500)}`); return r; };
const hex = (a) => `0x${(a >>> 0).toString(16)}`;
const mem = (a, n) => { step(`dump:${hex(a)}:${n}:m.bin`); return fs.readFileSync(path.join(out, 'm.bin')); };
// the core's start, as in the other runs: the loader's place is not reached by itself
for (const t of ['wait:1500', 'write:0x61e43b88=00f00000', 'write:0xa26e2694=ff030000', 'write:0xa26e2698=ff030000',
  'write:0x6084417a=ca77', 'call:0x605af510:space=runtime', 'wait:4500']) step(t);
const WORK = 0xa3e00000, LOOK = WORK, ISPB = WORK + 64, SIZE = 5064;
const tables = (k) => {                     // omk_photo_look
  const b = Buffer.alloc(32);
  b.writeUInt32LE(k.mode, 0);
  b.writeUInt16LE(200, 4);
  ['contrast', 'highlights', 'midtones', 'shadows'].forEach((n, i) => b.writeInt8(k[n] ?? 0, 6 + i));
  step(`write:${hex(LOOK)}=${b.toString('hex')}`);
  const r = step(`call:0x${at[1]}:d0=${hex(LOOK)},d1=${hex(ISPB)},frame=0x0/0,limit=40000000,space=runtime`);
  const o = mem(ISPB, SIZE);
  if (o.readUInt16LE(0) !== 1) throw new Error(`no tables: ${JSON.stringify(r).slice(0, 300)}`);
  return o;
};
let bad = 0;
const check = (what, ok) => { console.log(`${ok ? 'ok' : 'FAILED'}: ${what}`); if (!ok) bad++; };
const tone = (b) => Array.from({ length: 256 }, (_, i) => b.readUInt16LE(1568 + 2 * i));
const gamma = mem(0x60533338, 512), natural = mem(0x6053ff42, 512);
for (const [name, mode] of [['Natural', 2], ['a Colour Profile', 11]]) {
  const b = tables({ mode });
  check(`${name}: the camera's gamma, three times`, [0, 1, 2].every((c) => b.subarray(32 + 512 * c, 544 + 512 * c).equals(gamma)));
  check(`${name}: the camera's tone`, b.subarray(1568, 2080).equals(natural));
}
const was = tone(tables({ mode: 11 }));
const middle = (k) => {                     // where a setting lifts the tone, as its centre of weight
  const d = tone(tables({ mode: 11, ...k })).map((v, i) => Math.max(0, v - was[i])), sum = d.reduce((a, v) => a + v, 0);
  return sum < 1000 ? -1 : Math.round(d.reduce((a, v, i) => a + v * i, 0) / sum);
};
const [lo, mid, hi] = [middle({ shadows: 7 }), middle({ midtones: 7 }), middle({ highlights: 7 })];
check(`Shadows, Midtones and Highlights lift their own part (around ${lo}, ${mid}, ${hi} of 255)`, lo > 20 && lo < 90 && mid > 95 && mid < 160 && hi > 165);
process.exit(bad ? 1 : 0);
