// The button function Subject Selection (omkit3/ext/cadfind: controls.c, select_step and draw_more in main.c) in OM-Emu: given to
// the Rec button in Button Settings, then pressed and held with the dial. With [CADFIND] test = on and no detector two stand-in
// subjects are there, one going round (white) and one that stays. OM-Emu has no image engine: no detector runs here.
//
//   OM_FW_DIR=DIR_OF_THE_FIRMWARE_FILE node omkit/emu/find_select.mjs OM_EMU BUILD CARD OUT
//
// BUILD and CARD as for find_controls.mjs. Checked after each press: which subject comes first in the frames' list, their colours,
// the marks at its corners and whether "Lock" is on the frames' surface, and that both go again with the camera's own erasing. Then
// the arrow pad, which is the camera's own while nothing is locked. OUT gets the menu's pictures and lock.pgm, the surface with the word.
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { pathToFileURL } from 'node:url';

const [emu, build, from, out] = process.argv.slice(2, 6).map((p) => path.resolve(p));
if (!out) throw new Error('OM_EMU BUILD CARD OUT');
const { openSession } = await import(pathToFileURL(path.join(emu, 'emu/host/session.mjs')));
const START = ['wait:1500', 'write:0x61e43b88=00f00000', 'write:0xa26e2694=ff030000', 'write:0xa26e2698=ff030000',
  'write:0x6084417a=ca77', 'call:0x605af510:space=runtime', 'wait:7000', 'write:0x608442e6=dff01c'];
const card = path.join(out, 'card'), blank = path.join(out, 'blank.omsd');
fs.rmSync(card, { recursive: true, force: true });
fs.mkdirSync(out, { recursive: true });
fs.cpSync(from, card, { recursive: true });
const find = path.join(card, 'OMKIT/CADFIND');
for (const n of fs.readdirSync(find)) if (n.endsWith('.BIN')) fs.rmSync(path.join(find, n));
fs.writeFileSync(path.join(find, 'BIRD.BIN'), 'none\n');       // a detector to choose, which does not load: then the stand-ins
const ini = path.join(card, 'OMKIT/OMKIT.INI'), text = fs.readFileSync(ini, 'latin1');
fs.writeFileSync(ini, text.replace(/^\[CADFIND\]\r?\n/m, '$&test = on\r\n').replace(/^save = .*$/m, 'save = 0')
  .replace(/^subject = none/m, 'subject = BIRD'), 'latin1');
execFileSync('node', ['emu/bin/card.mjs', 'new', blank, '--model', 'E148', '--force'], { cwd: emu });
const s = await openSession({ model: 'E148', patch: [path.join(build, 'OMKit/release/platforms/om5m2/fw1100/patch.json')],
  card: blank, cardDir: [card], nand: 'bin', modCode: ['0x6345a000-0x6375a000'], out, goOn: true });
const step = (t) => { const r = s.step(t); if (!r.ok) throw new Error(`${t}: ${JSON.stringify(r).slice(0, 600)}`); return r; };
const steps = (...l) => l.forEach(step);
const mem = (a, n) => { step(`dump:0x${(a >>> 0).toString(16)}:${n}:m.bin`); return fs.readFileSync(path.join(out, 'm.bin')); };
const hex = (a) => `0x${(a >>> 0).toString(16)}`;
let bad = 0;
const check = (what, ok) => { console.log(`${ok ? 'ok' : 'FAILED'}: ${what}`); if (!ok) bad++; };

steps(...START, 'wait:1500', 'menu', 'wait:800', 'left', 'main_dial:-4', 'ok', 'ok', 'down', 'down', 'down', 'ok',      // Button Settings, Rec
  'up', 'up', 'up', 'up', 'up', 'left', 'left', 'shot:function.png', 'ok', 'shot:buttons.png', 'menu', 'menu', 'menu', 'wait:900');
check('the camera\'s own setting of the button is as before (44)', step('setting:48').setting.value === 44);

// The display's task does not run in OM-Emu on this body: its call that draws the AF frames is run by itself, with the camera's
// drawing ended at its first word and a piece of memory as the surface
const LIST = 0xa264354a, COUNT = 0xa2643912, SITE = 0x60cc24b0, ERASE = 0x60cc1e28, DRAW = 0x60cca672, SURFACE = 0x60412932, RECORDS = LIST + 8 * 100, FRAME = 12;
const PLANE = 0xa3e00000, ROW = 448, ROWS = 240;
const w = mem(0x621b8790, 4).readUInt16LE(0), h = mem(0x621b8790, 4).readUInt16LE(2);
console.log(`the surface in use: ${w} x ${h}`);
let first = 0;
const look = (shot) => {                    // -> the frames' places, their colours, the word's box
  const keep = [mem(DRAW, 4), mem(SURFACE, 12)];
  const n = mem(COUNT, 2).readUInt16LE(0), list = mem(LIST, 8 * Math.max(n, 1));
  const at = [...Array(n).keys()].map((i) => [0, 1, 2, 3].map((k) => list.readInt16LE(8 * i + 2 * k)));
  const recs = Buffer.alloc(FRAME * n);
  at.forEach((r, i) => { r.forEach((v, k) => recs.writeInt16LE(k ? Math.max(v / 2 | 0, 0) : Math.max(v / 2 | 0, 0), FRAME * i + 2 * k)); recs.set([6, 6], FRAME * i + 8); });
  step(`write:${hex(RECORDS)}=${recs.toString('hex')}`);
  step(`write:${hex(DRAW)}=dff018`);
  step(`write:${hex(SURFACE)}=fccc${Buffer.from(Uint32Array.of(PLANE).buffer).toString('hex')}dff02c`);
  const before = mem(PLANE, ROW * ROWS);
  step(`call:${hex(SITE)}:d0=0x55,d1=${n},a0=${hex(RECORDS)},a1=1,frame=0xf0/108,stop=${hex(SITE + 7)}`);
  const after = mem(PLANE, ROW * ROWS), r = mem(RECORDS, FRAME * n), black = [], ink = [];
  for (let i = 0; i < after.length; i++) if (after[i] !== before[i]) (after[i] === 1 ? black : ink).push([i % ROW, i / ROW | 0]);
  if (shot) fs.writeFileSync(path.join(out, shot), Buffer.concat([Buffer.from(`P5 ${ROW} ${ROWS} 6\n`), after]));
  step(`call:${hex(ERASE)}:d0=0x55,d1=${n},a0=${hex(RECORDS)},a1=0,frame=0xf0/108,stop=${hex(ERASE + 7)}`);
  if (first) check(`the surface as it was after the camera's erasing (${ink.length + black.length} pixels)`, mem(PLANE, ROW * ROWS).equals(before));
  else for (let y = 0; y < ROWS; y += 4) step(`write:${hex(PLANE + y * ROW)}=${'00'.repeat(ROW * 4)}`);
  step(`write:${hex(DRAW)}=${keep[0].toString('hex')}`);
  step(`write:${hex(SURFACE)}=${keep[1].toString('hex')}`);
  return { at, colours: String([...Array(n).keys()].map((i) => r[FRAME * i + 9])), marks: ink.length, word: black.length };
};
look();                                     // the memory used as the surface: empty from here
first = 1;
const still = (l) => String(l.at[0]) === '125,112,100,75';
const say = (l) => `${l.at.map((r) => r.join(',')).join('  ')}; colours ${l.colours}; the marks (and word): ${l.marks} pixels, the word\'s edge: ${l.word}`;
const PRESS = ['rec:down', 'wait:200', 'rec:up', 'wait:400'];
let l = look();
check(`free: the one going round is white, no word (${say(l)})`, l.colours === '4,4,3' && !l.word && l.marks === 96 && !still(l));
steps('rec:down', 'wait:300');
l = look('lock.pgm');
check(`the button down: "Lock" on the same one (${say(l)})`, l.colours === '4,4,3' && l.marks > 96 + 90 && l.word > 60 && !still(l));
steps('rec:up', 'wait:500');
l = look();
check(`and up: still locked (${say(l)})`, l.word > 60 && !still(l));
steps('rec:down', 'wait:200', 'main_dial:+1', 'wait:300', 'rec:up', 'wait:400');
l = look();
check(`held with a dial: "Lock" on the other one (${say(l)})`, l.word > 60 && still(l) && l.colours === '4,3');
const app = () => mem(0xa234f838, 1)[0];
for (const [key, other] of [['right', false], ['left', true], ['down', false], ['up', true]]) {
  steps(key, 'wait:400');
  l = look(key === 'up' ? 'still.pgm' : undefined);
  check(`locked, ${key}: the next one (${say(l)})`, l.word > 60 && still(l) === other && app() === 1);
}
steps('ok', 'wait:400', 'shot:free.png');
l = look();
check(`locked, OK: free, no panel (${say(l)})`, !l.word && l.at.length > 1);
steps('ok', 'wait:600', 'shot:panel.png', 's1:down', 'wait:300', 's1:up', 'wait:900', ...PRESS);
l = look();
check(`free, OK is the camera's; then locked again (${say(l)})`, l.word > 60);
steps(...PRESS);
l = look();
check(`pressed again: no word (${say(l)})`, !l.word);
steps(...PRESS);
l = look();
check(`and again: locked (${say(l)})`, l.word > 60);
steps('menu', 'wait:600', 'menu', 'wait:900');
l = look();
check(`after the menu: free (${say(l)})`, !l.word && l.at.length >= 2);
steps('call:0x60cff172:d0=48,d1=3431,space=runtime', 'wait:200');
check('Face Selection chosen: the camera keeps it itself', step('setting:48').setting.value === 3431);
steps(...PRESS);
check(`its press does not lock (${say(l = look())})`, !l.word);
s.close();
process.exit(bad ? 1 : 0);
