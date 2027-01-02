// look_file.cjs om3|ep7|effects|card|carried|old|damaged FOLDER: the first looks of LookLab's library as FILMS.BIN or LOOKS.BIN, for run_strip.py's
// "looks". The others take the card's OMKIT folder: effects: 20 of them as recipes (Clarity +2) in RECIPES/CAMERA.TXT; card: the CAMERA.TXT every case
// starts with, the four of tools/dev/films-test.json and the release's six in black and white; carried: the same with a recipe more, last, on a film
// in the file (D410, made up here); old: that file as CADCOLOR/RECIPES.TXT, from before D463; damaged: it as CAMERA.BAK too, and a character of the
// first recipe spoilt in the .TXT
const fs = require('node:fs');
const path = require('node:path');
const { filmsBin, ep7Bin } = require('../../looklab/bank.js');
const CODE = require('../../looklab/photocode.js');
const { films } = JSON.parse(fs.readFileSync(path.join(__dirname, '../../looklab/films.json'), 'utf8'));
const [camera, folder] = process.argv.slice(2), own = (ext) => path.join(folder, 'RECIPES/CAMERA.' + ext);
const zero = () => Array(12).fill(0);
const look = (f) => ({ ...f, blacks: -3, clarity: 2, split: [5, 4, 0, 0] });
if (camera === 'om3') fs.writeFileSync(path.join(folder, 'FILMS.BIN'), filmsBin(films.slice(0, 20).map(look)));
else if (camera === 'ep7') fs.writeFileSync(path.join(folder, 'LOOKS.BIN'), ep7Bin(films.slice(0, 32).map(look)));
else if (camera === 'effects') fs.writeFileSync(own('TXT'), CODE.recipesTxt(films.slice(0, 20).map(look)));
else if (['card', 'carried'].includes(camera)) {
  const mono = ['Caduceus-BW Neutral: S-Gf400000000000000000000', 'Caduceus-BW Red Filter: oeV>N00031000000000000000', 'Caduceus-BW Yellow Sky: nIZwF00000000000000000000', 'Caduceus-BW Sepia Print: :.y!S0rAc1@@r310000000000', 'Caduceus-BW Grain Std: t@.(^00if3000000000000000', 'Caduceus-BW Hard Mono: GdNcb009c4@Si900000000000'].map((text) => ({ text }));   // IMPORT.TXT's
  const list = JSON.parse(fs.readFileSync(path.join(__dirname, '../../tools/dev/films-test.json'), 'utf8')).map((f) => ({ hue: zero(), light: zero(), sat: zero(), wb: null, contrast: 0, sharpness: 0, shading: 0, shadows: 0, midtones: 0, highlights: 0, ...f }));
  let lines = [];
  if (camera === 'carried') {
    const Films = require('../../looklab/films.js'), n = { ...CODE.empty(), mix: [3, 2, -2, 1, 0, 3], hue: [3, 0, 2, -4, 0, 0, 5, 0, -3, 0, 2, 0], csat: [-6], curve: [[0, 20], [128, 120], [255, 240]] };
    list.push(Films.recipe(Films.fromBlock('Made up', require('../../looklab/tables.js').build(n, null)))); lines = Films.lines(list);
  }
  const text = Buffer.from(CODE.recipesTxt(list, { save: 0, mono }, lines)).toString('latin1');
  fs.writeFileSync(own('TXT'), text, 'latin1');
} else if (camera === 'old') fs.renameSync(own('TXT'), path.join(folder, 'CADCOLOR/RECIPES.TXT'));
else if (camera === 'damaged') {
  const [txt, bak] = [own('TXT'), own('BAK')], text = fs.readFileSync(txt, 'latin1');
  fs.writeFileSync(bak, text, 'latin1');
  fs.writeFileSync(txt, text.replace(/^(Caduceus [^:]*: .{8})(.)/m, (_, a, c) => a + (c === '0' ? '1' : '0')), 'latin1');
} else throw new Error('om3, ep7, effects, card, carried, old or damaged');
