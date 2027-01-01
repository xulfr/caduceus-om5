// The crops in the camera's own Image Aspect (core patch 0084), in OM-Emu: the Super Control Panel's cell and bar, the menu's
// page, the frame lines and the sign after each choice. It is not the camera, and no photo is developed.
//
//   OM_FW_DIR=DIR_OF_THE_FIRMWARE_FILE node omkit/emu/aspect.mjs OM_EMU BUILD CARD OUT
//
// Checked: the camera's own setting holds the stock base after every choice; the bar has a sign for each shape. To look at in OUT: the names, the sizes, that
// xpan, 21-9, 16-9 and 4-3 each have lines of their own (rows 106/373, 85/394, 37/442, columns 40/680).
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
fs.cpSync(from, card, { recursive: true });
execFileSync('node', ['emu/bin/card.mjs', 'new', blank, '--model', 'E148', '--force'], { cwd: emu });
const s = await openSession({ model: 'E148', patch: [path.join(build, 'OMKit/release/platforms/om5m2/fw1100/patch.json')],
  card: blank, cardDir: [card], nand: 'bin', modCode: ['0x6345a000-0x6375a000'], out, goOn: true });
let bad = 0;
const go = (text) => {
  for (const t of text.split(' ')) {
    const r = s.step(t);
    if (!r.ok) throw new Error(`${t}: ${JSON.stringify(r).slice(0, 400)}`);
  }
};
const base = (name, value) => {
  const r = s.step('setting:269'), got = (r.setting ?? r).value, ok = got === value;
  bad += !ok;
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: Image Aspect holds ${got}`);
};
const bar = (keys, name, value) => {        // the bar from Live View, a choice, Live View again
  go(`ok wait:600 ok wait:600 ${keys} wait:300 shot:${name}-bar.png ok wait:800 shot:${name}.png`);
  base(name, value);
};
// The bar's signs: the shapes' list in the table the camera reads now (CADFIND gives it a copy with an entry more), each row's
// picture one the camera's picture table has
const word = (addr) => {
  const r = s.step(`read:0x${addr.toString(16)}:4`);
  return Buffer.from((r.read ?? r).hex.replace(/\s/g, ''), 'hex').readUInt32LE(0);
};
const signs = () => {
  const entry = word(0x611b3f08) + 11 * 44, list = word(entry + 4), n = word(entry + 8), got = [];
  for (let i = 0; i < Math.min(n, 8); i++) {
    if (word(0xa3435ccc + 4 * (word(list + 12 * i + 4) >>> 16)) !== 0xa3435cb8) got.push(word(list + 12 * i));
  }
  const ok = word(entry) === 0x11 && got.join() === '1,3,2,9,4,5,7,6';
  bad += !ok;
  console.log(`${ok ? 'ok  ' : 'FAIL'} bar: signs for the shapes ${got.join()} of ${n}`);
};
go(START.join(' '));
go('ok wait:800 down down right right main_dial:-1 wait:300 shot:cell.png');     // from 4:3 back: XPan
base('cell', 3);
signs();
go('ok wait:600 shot:xpan-bar.png ok wait:800 shot:xpan.png');
bar('left', '21-9', 3);
bar('left', '5-4', 1);
bar('left left left left', '16-9', 3);
bar('left', '4-3', 1);
go('menu wait:800 left main_dial:-8 main_dial:-8 main_dial:-8 main_dial:-7 wait:200 down down down ok wait:500');
for (const n of ['xpan', '21-9', '5-4']) go(`up wait:200 shot:page-${n}.png`);
go('ok wait:500 shot:line.png');
base('page', 1);
s.close();
console.log(bad ? `${bad} FAILED` : 'done');
process.exit(bad ? 1 : 0);
