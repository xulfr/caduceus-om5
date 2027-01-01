// Subject Detection in the camera's own controls (omkit3/ext/cadfind/controls.c), in OM-Emu: Button Settings, a press, the dial
// while held, the Super Control Panel, a restart. OM-Emu has no image engine: no detector runs here, and it is not the camera.
//
//   OM_FW_DIR=DIR_OF_THE_FIRMWARE_FILE node omkit/emu/find_controls.mjs OM_EMU BUILD CARD OUT
//
// BUILD is omkit3/build.py's output, CARD an unpacked `pack-card.py --find` card; stand-ins for two more detectors are added to a
// copy of it. OMKIT/CADFIND must hold a detector LIGHT that loads: copy BIRD.BIN and BIRD.DSP to LIGHT.BIN and LIGHT.DSP. OUT gets a frame of every step to look at. Checked: the subjects asked for, in order, from CADFIND's log lines in
// memory; that the camera's own settings never hold any of it.
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync, spawn } from 'node:child_process';
import { fileURLToPath, pathToFileURL } from 'node:url';

const [emu, build, from, out] = process.argv.slice(2, 6).map((p) => path.resolve(p)), only = process.argv[6];
if (!out) throw new Error('OM_EMU BUILD CARD OUT');
const { openSession } = await import(pathToFileURL(path.join(emu, 'emu/host/session.mjs')));
const START = ['wait:1500', 'write:0x61e43b88=00f00000', 'write:0xa26e2694=ff030000', 'write:0xa26e2698=ff030000',
  'write:0x6084417a=ca77', 'call:0x605af510:space=runtime', 'wait:7000', 'write:0x608442e6=dff01c'];
const CORE = 0x6345a000, CORE_END = 0x6375a000;
let bad = 0;

async function run(name, steps, want, settings) {
  const dir = path.join(out, name), card = path.join(dir, 'card'), blank = path.join(dir, 'blank.omsd');
  fs.rmSync(card, { recursive: true, force: true });
  fs.mkdirSync(dir, { recursive: true });
  fs.cpSync(from, card, { recursive: true });
  for (const n of ['ANIMAL', 'BIRD']) fs.writeFileSync(path.join(card, `OMKIT/CADFIND/${n}.BIN`), 'none\n');
  const light = path.join(card, 'OMKIT/CADFIND/LIGHT.BIN'), bin = fs.readFileSync(light);
  bin.fill(0, 196, 208);                    // no self check: it would ask the image engine
  fs.writeFileSync(light, bin);
  const ini = path.join(card, 'OMKIT/OMKIT.INI');
  fs.writeFileSync(ini, fs.readFileSync(ini, 'latin1').replace('subject = none', 'subject = BIRD'), 'latin1');
  execFileSync('node', ['emu/bin/card.mjs', 'new', blank, '--model', 'E148', '--force'], { cwd: emu });
  const s = await openSession({ model: 'E148', patch: [path.join(build, 'OMKit/release/platforms/om5m2/fw1100/patch.json')],
    card: blank, cardDir: [card], nand: 'bin', modCode: ['0x6345a000-0x6375a000'], out: dir, goOn: true });
  const step = (t) => {
    const r = s.step(t);
    if (!r.ok) throw new Error(`${name}: ${t}: ${JSON.stringify(r).slice(0, 400)}`);
    return r;
  };
  let heard = [];
  const listen = () => {                    // the run's log, in core's memory
    step(`dump:0x${CORE.toString(16)}:${CORE_END - CORE}:mem.bin`);
    const text = fs.readFileSync(path.join(dir, 'mem.bin')).toString('latin1'), lines = new Map();
    fs.rmSync(path.join(dir, 'mem.bin'));
    for (const m of text.matchAll(/^ *(\d+) ([WI]) CADFIND: (?:looking for (\w+)|(\w+): a file too short: not used)/gm))
      lines.set(`${m[1]} ${m[3] ?? m[4]}`, [Number(m[1]), m[3] ?? m[4]]);
    heard = heard.concat([...lines.values()].sort((a, b) => a[0] - b[0]).map((l) => l[1]));
    for (const m of text.matchAll(/^ *\d+ E .*$/gm)) { bad++; console.log(`FAILED ${name}: ${m[0]}`); }
  };
  for (const t of [...START, ...steps]) {
    if (t === 'again') {
      listen();
      for (const u of ['restart', ...START]) step(u);
    } else {
      step(t);
    }
  }
  listen();
  const kept = Object.fromEntries(Object.keys(settings).map((id) => [id, step(`setting:${id}`).setting.value]));
  s.close();
  const ok = JSON.stringify(heard) === JSON.stringify(want) && JSON.stringify(kept) === JSON.stringify(settings);
  if (!ok) bad++;
  console.log(`${name}: ${ok ? 'ok' : 'FAILED'}  subjects ${heard.join(' ')}; settings ${JSON.stringify(kept)}` +
    (ok ? '' : `\n  not ${want.join(' ')}; ${JSON.stringify(settings)}`));
}

const TO_LIST = ['menu', 'wait:800', 'left', 'main_dial:-4', 'ok', 'ok', 'down', 'down', 'down', 'ok'];      // gear 1, Button Settings, Rec
const PRESS = ['rec:down', 'wait:100', 'rec:up', 'wait:900'];
const HOLD = (n, shot) => ['rec:down', 'wait:400', ...Array(n + 1).fill('main_dial:+1'), 'wait:900', `shot:${shot}`, 'rec:up', 'wait:600'];
// The list on the card: Off, ANIMAL, BIRD, LIGHT. The first step of a held dial opens the bar alone
const runs = {
  button: () => run('button', [...TO_LIST, 'up', 'up', 'up', 'up', 'up', 'left', 'left', 'left', 'shot:function.png', 'ok', 'shot:buttons.png',
    'menu', 'menu', 'menu', 'wait:500', ...PRESS, 'shot:off.png', ...PRESS, ...HOLD(1, 'light.png'), ...PRESS, ...HOLD(1, 'animal.png'),
    'wait:3000', 'again', 'shot:again.png', ...PRESS, ...PRESS],
  ['BIRD', 'BIRD', 'Light', 'ANIMAL', 'ANIMAL', 'ANIMAL'], { 1712: 0, 48: 44 }),
  panel: () => run('panel', ['ok', 'wait:800', 'right', 'down', 'shot:bird.png', 'main_dial:+1', 'wait:900', 'shot:light.png', 'main_dial:+1', 'wait:900',
    'shot:off.png', 'main_dial:+1', 'wait:900', 'shot:animal.png', 'ok', 'wait:300', 'shot:bar.png', 'main_dial:+1', 'wait:900',
    'shot:bar2.png', 'ok', 'wait:500', 'shot:shooting.png'],
  ['BIRD', 'Light', 'ANIMAL', 'BIRD'], { 1712: 0, 241: 0, 26: 3, 109: 0 }),
};
if (only) {
  await runs[only]();
} else {                                    // one machine to a process, both at once
  const ends = await Promise.all(Object.keys(runs).map((n) => new Promise((done) =>
    spawn(process.execPath, [fileURLToPath(import.meta.url), emu, build, from, out, n], { stdio: 'inherit' }).on('exit', done))));
  bad = ends.filter((e) => e !== 0).length;
}
process.exit(bad ? 1 : 0);
