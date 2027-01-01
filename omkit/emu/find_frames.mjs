// The frames of Subject Detection (omkit3/ext/cadfind/main.c, frame_draw and find_draw_list) in OM-Emu: with [CADFIND] test = on and
// no detector a stand-in subject goes round and another one stays. OM-Emu has no image engine: no detector runs here.
//
//   OM_FW_DIR=DIR_OF_THE_FIRMWARE_FILE node omkit/emu/find_frames.mjs OM_EMU BUILD CARD OUT
//
// BUILD and CARD as for find_controls.mjs. Checked: the list that is given to the display's task, and
// the colour each frame has when it goes to the camera's drawing (4 white, 3 grey, 6 the camera's green).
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
for (const n of fs.readdirSync(path.join(card, 'OMKIT/CADFIND'))) if (n.endsWith('.BIN')) fs.rmSync(path.join(card, 'OMKIT/CADFIND', n));
const ini = path.join(card, 'OMKIT/OMKIT.INI'), text = fs.readFileSync(ini, 'latin1');
if (!/^\[CADFIND\]\r?\n/m.test(text)) throw new Error('no [CADFIND] in the card\'s OMKIT.INI');
fs.writeFileSync(ini, text.replace(/^\[CADFIND\]\r?\n/m, '$&test = on\r\n').replace(/^save = .*$/m, 'save = 0'), 'latin1');
execFileSync('node', ['emu/bin/card.mjs', 'new', blank, '--model', 'E148', '--force'], { cwd: emu });
const s = await openSession({ model: 'E148', patch: [path.join(build, 'OMKit/release/platforms/om5m2/fw1100/patch.json')],
  card: blank, cardDir: [card], nand: 'bin', modCode: ['0x6345a000-0x6375a000'], out, goOn: true });
const step = (t) => { const r = s.step(t); if (!r.ok) throw new Error(`${t}: ${JSON.stringify(r).slice(0, 600)}`); return r; };
for (const t of [...START, 'wait:3200']) step(t);
const mem = (a, n) => { step(`dump:0x${a.toString(16)}:${n}:m.bin`); return fs.readFileSync(path.join(out, 'm.bin')); };
const hex = (a) => `0x${(a >>> 0).toString(16)}`;
let bad = 0;
const check = (what, ok) => { console.log(`${ok ? 'ok' : 'FAILED'}: ${what}`); if (!ok) bad++; };
for (const l of mem(0x6345a000, 0x300000).toString('latin1').split('\n').filter((l) => /^ *\d+ [WIE] (CADFIND|CADBIRD)/.test(l)).slice(0, 12)) console.log(l);

// OM-Emu does not run the display's task on this body, so the place where it draws the AF frames is run by itself, with the
// camera's drawing (0x60cca672) ended at its first word: what our code hands to it is in the records and the trace
const LIST = 0xa264354a, COUNT = 0xa2643912, SITE = 0x60cc24b0, DRAW = 0x60cca672, RECORDS = LIST + 8 * 100, FRAME = 12;
step(`write:${hex(DRAW)}=dff018`);
const colours = (n) => {
  step(`write:${hex(RECORDS)}=${'000000000000000006060000'.repeat(n)}`);
  step(`trace:${hex(DRAW)}`);
  const r = step(`call:${hex(SITE)}:d0=0x55,d1=${n},a0=${hex(RECORDS)},a1=1,frame=0xf0/108,stop=${hex(SITE + 7)}`);
  if (process.env.WHY) console.log(JSON.stringify(r).slice(0, 1500));
  step('trace:off');
  const m = mem(RECORDS, FRAME * n);
  return [...Array(n).keys()].map((i) => m[FRAME * i + 9]);
};
const n = mem(COUNT, 2).readUInt16LE(0), list = mem(LIST, 8 * Math.max(n, 1));
const at = [...Array(n).keys()].map((i) => [0, 1, 2, 3].map((k) => list.readInt16LE(8 * i + 2 * k)));
console.log('the list:', at.join('  '));
const mine = (l) => l.length >= 2 && l[0][2] === 40 && l[1][2] === 16 && l[1][0] - l[0][0] === 5;      // its head, and its eye in that: no body
check('three frames: the subject\'s head and its eye, another subject\'s body', n === 3 && mine(at) && at[2][2] === 100);
const ours = n === 3 ? colours(3) : [];
check(`ours are white, white, grey (${ours})`, String(ours) === '4,4,3');
step(`write:${hex(LIST)}=${'e000'}`);        // another place: a list of the camera's own
const theirs = colours(3);
check(`the camera's own stay green (${theirs})`, String(theirs) === '6,6,6');

// The camera's own AF points, as its focus task gives them while the C-AF or S-AF is in focus: put where it keeps them, then its own
// functions that hand them to the display and take them away. One is left, the nearest to the eye or body; ours stay
const u32 = (a) => mem(a, 4).readUInt32LE(0), CLUSTER = u32(0xa27515e4), le = (v) => { const b = Buffer.alloc(2 * v.length); v.forEach((x, i) => b.writeInt16LE(x, 2 * i)); return b.toString('hex'); };
const now = () => { const k = mem(COUNT, 2).readUInt16LE(0), l = mem(LIST, 8 * Math.max(k, 1)); return [...Array(k).keys()].map((i) => [0, 1, 2, 3].map((j) => l.readInt16LE(8 * i + 2 * j))); };
const points = [];
for (let y = 60; y <= 420; y += 36) for (let x = 60; x <= 580; x += 52) points.push([x, y, 30, 24]);
step(`write:${hex(CLUSTER + 6)}=${le([points.length])}`);
for (let i = 0; i < points.length; i += 20) step(`write:${hex(CLUSTER + 8 + 8 * i)}=${le(points.slice(i, i + 20).flat())}`);
step('call:0x606ddbc2');
let g = now();
const far = (p) => (p[0] - g[1][0]) ** 2 + (p[1] - g[1][1]) ** 2, least = Math.min(...points.map(far));
console.log('in focus:', g.join('  '));
check('in focus: our three stay, and one point of the camera\'s, the nearest', g.length === 4 && mine(g) && g[3][2] === 30 && far(g[3]) <= least * 1.5 + 200);
check('drawn white, white, grey, green', String(colours(4)) === '4,4,3,6');
step('wait:400');
g = now();
check(`ours go on with the subject (${g.join('  ')})`, g.length >= 3 && mine(g));
step(`write:${hex(CLUSTER + 5)}=01`);
step('call:0x606dd638');
g = now();
check('let go: our three alone', g.length === 3 && mem(CLUSTER + 5, 1)[0] === 0);

// The shutter button held half down (OM-Emu has no autofocus: no points of the camera's): our frames are there and go on
step('s1:down');
step('wait:700');
const h0 = now(), group = mem(0xa234f838, 1)[0];
step('wait:500');
const h1 = now();
step('s1:up');
step('wait:600');
check(`half-press held (screen group ${group}): three frames that follow (${h0[0]} then ${h1[0]})`, h0.length === 3 && h1.length === 3 && String(h0[0]) !== String(h1[0]));
check('and after it', now().length === 3);

// XPan, chosen in the Super Control Panel (aspect.mjs): the other subject, over its line (112 < 121 of 480), is none any more, and
// the one going round has frames only while its middle is in the photo
for (const t of ['ok', 'wait:800', 'down', 'down', 'right', 'right', 'main_dial:-1', 'wait:300', 'ok', 'wait:600', 'ok', 'wait:2500']) step(t);
const seen = [], away = [];
for (let k = 0; k < 20; k++) {
  step('wait:400');
  const m = mem(COUNT, 2).readUInt16LE(0), l = mem(LIST, 8 * Math.max(m, 1));
  (m ? seen : away).push([...Array(m).keys()].map((i) => l.readInt16LE(8 * i + 2)));
}
console.log('in XPan, the middles down the picture:', seen.join('  '), `; without frames ${away.length} of 20`);
check('XPan: one subject at a time, inside the lines (a pass or two late)', seen.length > 3 && seen.every((l) => l.length === 2 && l[0] >= 90 && l[0] <= 360));
let free = null;                             // no subject: the camera's points as always
for (let k = 0; k < 40 && !free; k++) {
  step('wait:200');
  if (mem(COUNT, 2).readUInt16LE(0)) continue;
  step(`write:${hex(CLUSTER + 6)}=${le([points.length])}`);
  step('call:0x606ddbc2');
  free = now();
  step(`write:${hex(CLUSTER + 5)}=01`);
  step('call:0x606dd638');
}
check('no subject: all of the camera\'s points, and none when it lets go', free && String(free) === String(points) && !mem(COUNT, 2).readUInt16LE(0));
s.close();
process.exit(bad ? 1 : 0);
