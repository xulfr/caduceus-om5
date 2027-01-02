// OM-Emu run of a photo's RAW under Studio (omkit3/DECISIONS.md D121; caddrv/rawphoto.c, cadcolor/photoraw.h): the whole card,
// the camera's own allocators, mailboxes, card list and filling of S. The playback task does not run in the lab, so this
// script stands in for it: it takes CADDRV's messages from the task's own mailbox with the firmware's receive call, checks them,
// and answers with the firmware's send call as slowly as it likes. It puts a picture's size and pixels where the development
// would. So these runs show the messages, the memory, the layout, the parameters, the tables and the keys; not a RAW that was read or
// developed, nor a time.
//
//   node omkit/emu/studio_raw.mjs EMU BUILD NEW_DIR [colour | off]
//
// colour: the short run, on a recipe already chosen with an effect (Clarity) in it: nothing the user does makes the UI read the picture
// mode, so the layout has to follow by itself.
//
// off: the card as it is packed (photo_raw = off, D183): the same photo opened and a dial turned; nothing is asked of the
// camera and its books stay as they were.
//
// EMU: OM-Emu's main with E148's firmware; BUILD: a folder with OMKit/ and an unpacked debug card as card-camera-debug/.
import fs from 'node:fs';
import { execFileSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const [emu, build, out] = process.argv.slice(2, 5).map((p) => path.resolve(p)), short = process.argv[5] === 'colour', off = process.argv[5] === 'off';
const here = path.dirname(fileURLToPath(import.meta.url));
fs.mkdirSync(out);
const { openSession } = await import(pathToFileURL(path.join(emu, 'emu/host/session.mjs')));

// the card: the build's, two photos made up, the newer with a RAW beside it (its content is not read here)
const card = path.join(out, 'card');
fs.cpSync(path.join(build, 'card-camera-debug'), card, { recursive: true });
const fixture = fs.readFileSync(path.join(here, '../../omkit3/modules/cadcolor/tests/photo_fixture.h'), 'utf8');
const jpg = Buffer.from(/photo_file\[\d+\] = \{([\d,\s]+)\}/.exec(fixture)[1].split(',').map(Number));
const orf = Buffer.alloc(300000);
orf.write('IIRO');
for (const [f, d] of [['100OMSYS/PC260001.JPG', jpg], ['101OMSYS/PC260002.JPG', jpg], ['101OMSYS/PC260002.ORF', orf]]) {
  fs.mkdirSync(path.join(card, 'DCIM', path.dirname(f)), { recursive: true });
  fs.writeFileSync(path.join(card, 'DCIM', f), d);
}

// the RAW preview is off unless the card's OMKIT.INI turns it on (D183)
const iniFile = path.join(card, 'OMKIT/OMKIT.INI'), ini = fs.readFileSync(iniFile, 'latin1').replace(/^photo_raw = .*\r?\n/m, '');
if (!/^\[CADCOLOR\]\r?\n/m.test(ini)) throw new Error('OMKIT.INI has no [CADCOLOR]');
if (!off) fs.writeFileSync(iniFile, ini.replace(/^\[CADCOLOR\]\r?\n/m, (l) => `${l}photo_raw = on\r\n`), 'latin1');
fs.mkdirSync(path.join(card, 'OMKIT/RECIPES'), { recursive: true });
if (short) fs.rmSync(path.join(card, 'OMKIT/RECIPES/IMPORT.TXT'), { force: true });      // its recipes would come first
if (short) execFileSync('node', [path.join(here, 'look_file.cjs'), 'effects', path.join(card, 'OMKIT')]);
const blank = path.join(out, 'blank.omsd'), log = path.join(out, 'CORE.LOG');
execFileSync('node', ['emu/bin/card.mjs', 'new', blank, '--model', 'E148'], { cwd: emu });
process.chdir(emu);
const s = await openSession({ model: 'E148', patch: [path.join(build, 'OMKit/release/platforms/om5m2/fw1100/patch.json')],
  card: blank, cardDir: [card], nand: 'bin', modCode: ['0x6345a000-0x6375a000'], out, cardGet: [`OMKIT/LOG/CORE.LOG=${log}`],
  c3d: process.env.SCREENS ? 'native' : undefined });

let bad = 0;
const check = (what, got, want) => {
  const ok = JSON.stringify(got) === JSON.stringify(want);
  if (!ok) { bad++; console.log(`FAILED ${what}: ${JSON.stringify(got)}, not ${JSON.stringify(want)}`); }
  return ok;
};
const steps = (text) => {
  const r = s.run(text.split(/\s+/).filter(Boolean));
  const f = r?.find?.((x) => x.ok === false);
  if (f) throw new Error(`${f.token}: ${JSON.stringify(f).slice(0, 600)}`);
  return r;
};
const read = (at, len) => Buffer.from(steps(`read:0x${(at >>> 0).toString(16)}:${len}`)[0].hex, 'hex');
const u16 = (at) => read(at, 2).readUInt16LE(0), u32 = (at) => read(at, 4).readUInt32LE(0);
let calls = 0;
const call = (fn, regs, more = {}) => {
  const f = path.join(out, `call-${calls++}.json`);
  fs.writeFileSync(f, JSON.stringify({ fn: `0x${fn.toString(16)}`, space: 'runtime', regs, limit: 3000000, ...more }));
  const r = steps(`call:@${f}`)[0];
  return { d0: parseInt(r.call?.regs?.d0 ?? r.regs?.d0, 16) >>> 0, a0: parseInt(r.call?.regs?.a0 ?? r.regs?.a0, 16) >>> 0,
    reads: (r.call?.reads ?? r.reads ?? []).map((x) => Buffer.from(x.hex, 'hex')), r };
};
const MBX_SEND = 0x600514ac, MBX_GET = 0x600513dc, SIZE = 0x614e22d8, YC = 0x614e218a, FULL = 0x614e251b, ADDRESS = 0x60412932;
const word = (v) => { const b = Buffer.alloc(4); b.writeUInt32LE(v >>> 0); return b.toString('hex'); };
// the playback task's next message, or null
const message = () => {
  const r = call(MBX_GET, { d0: u16(0x60041872), d1: 0, a0: 'scratch' },
    { scratch: 64, mem: [['scratch', '=scratch+16'], ['scratch+4', word(16)]], read: [['scratch+16', 16]] });
  if (r.d0) return null;
  const b = r.reads[0];
  return { reply: b.readUInt32LE(0), serial: b.readUInt32LE(4), what: b.readUInt32LE(8), arg: b.readUInt32LE(12) };
};
const answer = (m, status) => check('the answer is sent', call(MBX_SEND, { d0: m.reply, d1: 0, a0: 'scratch' },
  { scratch: 64, mem: [['scratch', '=scratch+16'], ['scratch+4', word(12)], ['scratch+16', word(status) + word(m.serial) + word(0)]] }).d0, 0);
// what is taken, in the camera's own books: the image heap's layout (asked for, in force, refused), the take, the free blocks of
// the image heap, the files' pool whole or not
const books = () => ({ layout: [u16(0xa263fbd4), u16(0xa263fbd6), u16(0xa263fbd8) & 2], take: u16(0x620d12c8) ? 1 : 0,
  images: u16(0xa263fbdc + 80), files: u16(0xa263fd2c + 80) === 4096 });
const S = () => {                            // S as the firmware fills it for the development now, our hook in it: mode, number
  const b = call(0x614ce7d9, { a0: 'scratch' }, { scratch: 36864, mem: [['scratch+4', '=scratch+256'], ['scratch+16', '9200']],
    read: [[`scratch+${256 + 0x7000}`, 0x340]] }).reads[0];
  return [b[0x3f], b[0x5d]];
};
const hex = (v) => `0x${(v >>> 0).toString(16)}`;
// a message of kind `what` within some seconds of the lab's time
const wait = (what, name) => {
  for (let i = 0; i < 30; i++) {
    const m = message();
    if (m) { check(`${name}: the message`, m.what, what); return m; }
    steps('wait:200');
  }
  throw new Error(`${name}: no message`);
};
const quiet = (name) => { steps('wait:1500'); check(`${name}: no message`, message(), null); };

const TOLD = { layout: [1, 1, 0], take: 1, images: 3536, files: false };       // 560 blocks of 72064 bytes
// all of it back, and the layout the picture modes' own again (0x6031a179's): asked for, in force at the next use of the heap
const FREE = { layout: [2, 1, 0], take: 0, images: 4096, files: true };
// Studio open, the look list, its second recipe, the newest photo (the rear dial: past Art and Mono; the front dial: the actions, Photo is the fifth; D337)
const OPEN = short ? 'write:0x608442e6=dff01c s1 ok ok wait:1500 sub_dial:+3 wait:3000 main_dial:+1 wait:300 main_dial:+4 wait:300 ok wait:1000' : 'write:0x608442e6=dff01c s1 ok ok wait:1500 sub_dial:+3 wait:1000 right wait:1000 main_dial:+1 wait:300 main_dial:+4 wait:300 ok wait:1000';
const load = (name) => {
  const m = wait(0, name), b = read(m.arg, 12), node = read(b.readUInt32LE(0), 0x60);
  check(`${name}: a RAW, whole`, [b.readUInt32LE(4), node.readUInt16LE(38), node.readUInt32LE(64)], [6, 2, orf.length]);
  check(`${name}: the memory`, books(), TOLD);
  return { m, h: b.readUInt32LE(8) };
};
const make = (name, want) => {
  const m = wait(2, name);
  check(`${name}: Current`, read(m.arg + 6, 2).readUInt16LE(0), 0x92);
  check(`${name}: the look in S`, S(), want);
  return m;
};
// the picture the development would leave: bars of colour, a slope from dark to light
const picture = (at, w, h, pitch) => {
  const rows = Buffer.alloc(pitch * h), hues = [[128, 128], [90, 200], [60, 90], [200, 110], [100, 150], [160, 60]];
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x += 2) {
      const [cb, cr] = hues[Math.floor(6 * x / w)], v = 40 + Math.floor(180 * y / h), o = y * pitch + 2 * x;
      rows[o] = rows[o + 2] = v; rows[o + 1] = cb; rows[o + 3] = cr;
    }
  }
  s.player.session.lab.sim.write(at, rows);
};

try {
  steps('wait:1500 write:0x61e43b88=00f00000 write:0xa26e2694=ff030000 write:0xa26e2698=ff030000 write:0x6084417a=ca77 call:0x605af510:space=runtime wait:4500');
  check('at the start', books(), { layout: [0, 0, 0], take: 0, images: 4096, files: true });

  if (off) {
    const still = { take: 0, images: 4096 }, taken = () => { const b = books(); console.log(`  the camera's books: ${JSON.stringify(b)}`); return { take: b.take, images: b.images }; };
    steps(OPEN);
    quiet('the photo opened');
    steps('ok wait:500 right wait:2500');
    quiet('at rest');
    check('nothing taken', taken(), still);
    steps('s1 wait:1500');
    quiet('left');
    check('nothing taken, after', taken(), still);
  } else if (short) {
    steps(OPEN);
    const { m: first, h: mem } = load('the reading');
    const size = call(SIZE, { d0: mem }).a0;
    steps(`write:${hex(size)}=8007a005`);
    picture(call(ADDRESS, { d0: call(YC, { d0: mem }).d0 & 0xffff }).d0, 1920, 1440, 3840);
    answer(first, 0);
    answer(make('the look', [11, 1]), 0);
    steps('wait:2500');
    quiet('at rest');
    steps('sub_dial:+1 wait:1600');
    check('Live View: given back', { ...books(), layout: 0, files: 0 }, { ...FREE, layout: 0, files: 0 });
    // the recipe goes into use with its effect, whose stills need the large layout themselves
    steps('s1 wait:1500');
    check('left', books(), { ...FREE, layout: [1, 1, 0] });
  } else {
  // the RAW is asked for once the photo is there; its development once the dial rests; the picture then takes the JPEG's place
  steps(OPEN);
  let { m, h } = load('the reading');
  steps('wait:500 shot:1-reading.png');
  const size = call(SIZE, { d0: h }).a0, id = call(YC, { d0: h }).d0 & 0xffff, at = call(ADDRESS, { d0: id }).d0, full = call(FULL, { d0: h }).d0;
  steps(`write:${hex(size)}=8007a005`);     // 1920 x 1440
  picture(at, 1920, 1440, 3840);
  // the lab has no window to the image heap, where the full picture is: its buffer is the other one's until the close-up is seen
  const was = u32(full);
  steps(`write:${hex(full)}=${word(id)}`);
  answer(m, 0);
  m = make('the first look', [11, 1]);
  steps('shot:2-developing.png');
  answer(m, 0);
  steps('wait:2500 shot:3-raw.png');
  check('the picture leaves the memory taken', books(), TOLD);
  quiet('at rest');

  // the close-up, of the same development
  steps(`sub_dial:-1 wait:2500 shot:4-close.png write:${hex(full)}=${word(was)}`);
  quiet('the close-up');
  steps('sub_dial:+1 wait:2500');

  // the lists: another recipe, and one more while the camera develops, made after it
  steps('ok wait:500 right wait:300 shot:5-turned.png');
  m = make('the next recipe', [11, 1]);
  steps('sub_dial:-1 wait:2000');
  check('one at a time', message(), null);
  answer(m, 0);
  m = make('a monochrome one', [12, 1]);
  answer(m, 0);
  steps('wait:2500 shot:6-mono.png');
  steps('sub_dial:-1 wait:300 sub_dial:-1');  // past Art
  answer(make('a picture mode of the camera', [2, 0]), 0);
  steps('wait:2500 sub_dial:+1');
  quiet('an ART filter is the photo as it was taken');

  // a half-press while the camera develops: the memory stays until it is done, then all of it goes back
  steps('sub_dial:+1 wait:300 sub_dial:+1 wait:300');
  m = wait(2, 'the last one');
  steps('s1 wait:1500');
  check('left while it develops', books(), TOLD);
  // as if a photo were still being made: one more block of the image heap in use, so the layout may not change yet
  const count = 0xa263fbdc + 80, use = (n) => steps(`write:${hex(count)}=${word(u16(count) - n).slice(0, 4)}`);
  use(1);
  answer(m, 0);
  steps('wait:1500 menu wait:1000 menu wait:1000');
  check('image memory in use: the layout stays, nobody is refused', books(), { ...FREE, layout: [1, 1, 0], images: 4095 });
  use(-1);
  steps('menu wait:1000 menu wait:1000');
  check('all given back', books(), FREE);

  // left while it reads: the camera's own reading is told to stop
  steps(OPEN.replace('sub_dial:+3 ', ''));          // it opens on Colour now, where it was left; the lists go round (D430)
  ({ m, h } = load('the second visit'));
  steps('s1 wait:1000');
  check('left while it reads', books(), TOLD);
  answer(m, 1);
  steps('wait:1500');
  check('all given back again', books(), FREE);
  quiet('after Studio');
  }
} catch (e) {
  bad++;
  console.log(`FAILED ${e.message}`);
}
s.close();
const said = fs.readFileSync(log, 'latin1');
let from = 0;
for (const t of off ? [/PC260002\.JPG shown/] : short ? [/subject key 11: .* clarity 2/, /look 1 developed in [\d.]+ s \(0\)/] : [/raw photo: PC260002\.ORF read in [\d.]+ s/, /look 1 developed in [\d.]+ s \(0\)/, /the RAW with this look/,
  /look 2 developed in [\d.]+ s \(0\)/, /look 3 developed in [\d.]+ s \(0\)/, /look 4 developed in [\d.]+ s \(0\)/, /look 5 developed in [\d.]+ s, left/]) {
  const f = said.slice(from).search(t);
  if (check(`CORE.LOG: ${t}`, f >= 0, true)) from += f;
}
check('CORE.LOG: the look in the picture', /made with the look \(look 1/.test(said), !off);
if (off) check('CORE.LOG: no RAW', /raw photo:/.test(said), false);
for (const l of said.split('\n')) if (/ [EW] (CADDRV|CADCOLOR): (?!trace: )/.test(l)) check('CORE.LOG', l.trim(), '');
console.log(`studio-raw: ${bad ? `${bad} FAILED` : 'ok'}`);
process.exit(bad ? 1 : 0);
