// LookLab's reader and writer of the OM-3's and E-P7's look files (looklab/bank.js), run by tests/test_formats.py
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');
const { readBank, filmsBin, ep7Bin, lost, shortName, ISO_LIST } = require('../looklab/bank.js');
const { openFile, nameProblem, fromLib, starters, starterOwn } = require('../looklab/app.js');
const library = JSON.parse(fs.readFileSync(path.join(__dirname, '../looklab/films.json'), 'utf8')).films;
const saved = (films) => JSON.parse(JSON.stringify(films));      // as the browser's store keeps them
const pick = (f, keys) => Object.fromEntries(keys.map((k) => [k, f[k]]));

const look = { name: 'Everything', hue: [5, -5, 1, 0, 0, 0, 0, 0, 0, 0, 0, 3], light: [4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -4], sat: [5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -5],
  wb: [3, -2], contrast: 2, sharpness: -5, shading: -4, shadows: 1, midtones: 2, highlights: -3, wb_mode: 'kelvin', kelvin: 7400, blacks: -3, whites: 5, balance: -2,
  glow: 3, clarity: 0, halation: 3, grain: 2, split: [4, 6, 9, 8], rgb: [2, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7], mix: [3, 0, 0, 1, 0, -6] };
const plain = { name: 'Plain', hue: Array(12).fill(0), light: Array(12).fill(0), sat: Array(12).fill(0), wb: null, contrast: 0, sharpness: 0, shading: 0, shadows: 0, midtones: 0, highlights: 0 };

{ // OM-3: the bytes of its docs/FORMATS.md, everything read back
  const b = Buffer.from(filmsBin([look, plain])), l = b.subarray(48, 48 + 1632), c = b.subarray(1680), r = l.subarray(32);
  assert.equal(b.length, 2112); assert.equal(b.toString('latin1', 0, 4) + l.toString('latin1', 0, 4) + c.toString('latin1', 0, 4), 'OMFSOM3POM3K');
  assert.equal(l.readUInt32LE(8), zlib.crc32(l.subarray(12))); assert.equal(c.readUInt32LE(8), zlib.crc32(c.subarray(12))); assert.equal(c.readUInt32LE(32), zlib.crc32(r.subarray(0, 64)));
  assert.deepEqual([r.readInt8(0), r.readInt8(1), r.readInt8(39), r.readInt8(47), r[51], r.readInt8(52), r[53], r.readInt8(54), r[55], r.readInt8(56), r[57]], [5, -5, -3, -3, 2, -5, 4, 3, 9, 4, 3]);
  assert.equal(r.readInt8(59) + 11 * r.readInt8(60), -6); assert.equal(r.readInt8(61) + 11 * r.readInt8(62), 12); assert.equal(c[36], 0xf2);
  const { films, camera } = readBank(b), keys = Object.keys(look);
  assert.equal(camera, 'om3'); assert.deepEqual(pick(films[0], keys), look); assert.equal(films[1].wb_mode, 'daylight');
  assert.deepEqual(Buffer.from(filmsBin(saved(films))), b);
}
{ // E-P7: + turns a hue the other way there; one effect a look
  const b = Buffer.from(ep7Bin([look, plain])), r = b.subarray(64);
  assert.equal(b.length, 64 + 160); assert.equal(b.readUInt32LE(16), zlib.crc32(b.subarray(20, 192), zlib.crc32(b.subarray(0, 16))));
  assert.deepEqual([r.readInt8(0), r.readInt8(1), r[28], r[29], r[47], r[32], r.readInt8(33), r[38], r[61], r[62]], [-5, 5, 1, 3, 1, 1, -3, 0x05, 0x34, 0x49]);
  const f = readBank(b).films[0], keys = ['name', 'hue', 'light', 'sat', 'wb', 'shading', 'shadows', 'midtones', 'highlights', 'blacks', 'whites', 'glow', 'halation', 'split', 'mix'];
  assert.deepEqual(pick(f, keys), pick(look, keys));
  assert.deepEqual(Buffer.from(ep7Bin(saved(readBank(b).films))), b);
  assert.equal(ep7Bin([plain])[4], 3);                           // no colour mix: version 3, which its older firmware reads too
  assert.deepEqual(lost(look, 'ep7'), ['contrast', 'sharpness', 'grain', 'RGB curves', 'tint balance', 'white balance mode']);
}
{ // what LookLab has no control for stays, and an edit changes only its own bytes
  const b = Buffer.from(filmsBin([look])), l = b.subarray(48, 1680), c = b.subarray(1680);
  l[32 + 49] = 3; l[32 + 48] = 2; l.write('Kodachrome 64', 1312, 'latin1'); l.writeUInt32LE(zlib.crc32(l.subarray(12)), 8);
  c.writeUInt32LE(zlib.crc32(l.subarray(32, 96)), 32); c[32 + 18] = 0xa3; c.writeUInt16LE(2, 4); c.writeUInt32LE(zlib.crc32(c.subarray(12)), 8);
  const films = saved(readBank(b).films);
  assert.equal(films[0].name, 'Kodachrome64'); assert.deepEqual(Buffer.from(filmsBin(films)), b);
  films[0].contrast = 1;
  const e = Buffer.from(filmsBin(films)).subarray(48 + 32, 48 + 96), was = l.subarray(32, 96);
  assert.deepEqual([...e].flatMap((x, i) => (x === was[i] ? [] : [i])), [41]);
  c[32 + 19] = 6; c.writeUInt32LE(zlib.crc32(c.subarray(12)), 8);
  assert.equal(readBank(b).films[0].only, 'om3'); assert.equal(lost(readBank(b).films[0], 'ep7'), null);
  l[40]++; assert.throws(() => readBank(b), /checksum/);
  assert.throws(() => readBank(b.subarray(0, 900)), /damaged/);
}
{ // an ISO: FILMISO.BIN's bytes (the OM-3's docs/FORMATS.md), read back, tied to its look
  const isos = [{ ...look, iso: 800 }, plain, { ...plain, name: 'Low', iso: 80 }, { ...plain, name: 'Top', iso: 102400 }];
  const b = Buffer.from(filmsBin(isos)), at = 68 + 1632 + 432, x = b.subarray(at);
  assert.equal(b.length, at + 176); assert.equal(b.toString('latin1', 48, 59), 'FILMISO.BIN'); assert.equal(x.toString('latin1', 0, 4), 'OMPI');
  assert.equal(x.readUInt32LE(8), zlib.crc32(x.subarray(12))); assert.equal(x.readUInt32LE(16), zlib.crc32(b.subarray(100, 164)));
  assert.deepEqual([0, 1, 2, 3].map((j) => x.readUInt16LE(20 + 8 * j)), [2048, 0, 1194, 3840]);
  const { films } = readBank(b);
  assert.deepEqual(films.map((f) => f.iso), [800, 0, 80, 102400]); assert.deepEqual(Buffer.from(filmsBin(saved(films))), b);
  films[0].contrast = 1; assert.equal(readBank(filmsBin(films)).films[0].iso, 800);      // an edited look keeps its own
  for (const n of ISO_LIST) assert.equal(readBank(filmsBin([{ ...plain, iso: n }])).films[0].iso, n);
  assert.deepEqual(lost(isos[2], 'ep7'), ['ISO']); assert.deepEqual(lost(isos[2], 'om3'), []);
  x[20]++; x.writeUInt32LE(zlib.crc32(x.subarray(12)), 8); assert.equal(readBank(b).films[0].iso, 0);    // not in the list: none, as on the OM-3
}
{ // the whole library through each file and back
  for (let i = 0; i < library.length; i += 20) {
    const films = library.slice(i, i + 20).map((f) => fromLib(f)), keys = ['name', 'sat', 'light', 'shadows', 'midtones', 'highlights', 'shading'];
    const cut = (f) => ({ ...pick(f, keys), light: f.light.map((v) => Math.max(-5, Math.min(5, v))) });
    assert.deepEqual(readBank(filmsBin(films)).films.map((f) => pick(f, keys)), films.map(cut));
    assert.deepEqual(readBank(ep7Bin(films)).films.map((f) => pick(f, [...keys, 'hue'])), films.map((f) => pick(f, [...keys, 'hue'])));
  }
}
assert.deepEqual(['Kodachrome 64', 'Ektachrome E100', 'CineStill 800T', 'Portra 400', 'A@B', 'Averyverylongone'].map(shortName),
  ['Kodachrome64', 'Ektachr E100', 'CineSti 800T', 'Portra 400', 'A?B', 'Averyverylon']);
assert.equal(readBank(Buffer.from('OM5F')), null);
{ // the recipe in a photo (looklab/photocode.js), against lines the camera's own code wrote (omkit3/modules/cadcolor/tests/note_lines.h)
  const C = require('../looklab/photocode.js');
  const unquote = (s) => s.replace(/\\(.)/g, '$1'), tests = path.join(__dirname, '../omkit3/modules/cadcolor/tests');
  const lines = [...fs.readFileSync(path.join(tests, 'note_lines.h'), 'latin1').matchAll(/^ {4}"(.*)",$/gm)].map((m) => unquote(m[1]));
  assert.equal(lines.length, 24);
  for (const l of lines) {
    const n = C.readNote(l); assert.ok(n && n.whole && n.hasCells && !n.later, l); assert.equal(C.writeNote(n), l);
    if (n.shift.some(Boolean)) n.zero = [0];                 // the camera sets it with a shift of 0 and 0 only
    const f = saved([C.look(n)])[0]; if (nameProblem(f.name)) continue;
    const back = C.readNote(C.line(f));                      // opened in LookLab and saved again: nothing lost, not even what it cannot show
    assert.deepEqual({ ...back, name: n.name }, n);
    f.contrast = 1; f.grain = 2; f.rgb[3] = 4;
    const cells = [...n.cells], rgb = [...n.rgb]; cells[12] = 1; if (C.look(n).rgb[3] !== 4) { C.look(n).rgb.forEach((v, i) => { rgb[i] = 2 * v; }); rgb[3] = 8; }
    assert.deepEqual({ ...C.readNote(C.line(f)), name: n.name }, { ...n, cells, rgb, grain: [2, n.grain[1], n.grain[2]] });
    for (const make of [filmsBin, ep7Bin]) assert.ok(make([f]).length);
  }
  // a photo: the comment in its field of 125 bytes, spaces and OMKit's mark behind it
  const photo = (text, head = [0xff, 0xd8, 0xff, 0xe1]) => { const b = Buffer.alloc(4000, 0x43); b.set(head); b.write('ASCII\0\0\0' + text.padEnd(108) + ' RAWFX=ok\0', 900, 'latin1'); return b; };
  const long = lines.reduce((a, b) => (a.length > b.length ? a : b)); assert.ok(long.length > 100);
  for (const l of lines) assert.deepEqual(C.fromPhoto(photo(l)), C.readNote(l));
  assert.ok(C.isPhoto(photo(long)) && C.isPhoto(photo(long, [0x49, 0x49, 0x52, 0x4f])) && !C.isPhoto(Buffer.from('OM5F')));
  assert.equal(C.fromPhoto(photo(long.slice(0, -1))), null); assert.equal(C.fromPhoto(photo('')), null);
  assert.ok(C.isOM3Photo(photo('Caduceus FILM 19 Astia 100F om3.1.AAAAAAAAAQAAAAAADwAAEQAAAAAPABDwABAAAAAAAAA')));
  // a photo from the card before (its colour settings alone)
  const old = unquote(/OLD_NOTE "(.*)"/.exec(fs.readFileSync(path.join(tests, 'test_photonote.c'), 'latin1'))[1]), o = C.fromPhoto(photo(old));
  assert.deepEqual([o.name, o.whole, o.hasCells, o.hue[3], o.light[11], o.rgb[7], o.shift], ['Portra 400', false, false, 2, -3, -10, [2, -1]]);
  assert.equal(C.look(o).wb_mode, 'camera');
  // every look there is, as a line and in RECIPES.TXT; in the words of a message, more than once
  const all = [look, ...library.slice(0, 31)], txt = Buffer.from(C.recipesTxt(all)).toString('latin1'), got = C.fromText(txt).map(C.look);
  const keys = ['name', 'hue', 'light', 'sat', 'wb', 'contrast', 'sharpness', 'shading', 'shadows', 'midtones', 'highlights'];
  assert.ok(txt.startsWith('# Caduceus recipes 1, save 0\r\n') && txt.endsWith('# End: 32 recipes\r\n')); assert.deepEqual(got.map((f) => pick(f, keys)), all.map((f) => ({ ...pick(f, keys), wb: f.wb && f.wb.some(Boolean) ? f.wb : null })));
  assert.deepEqual(pick(got[0], Object.keys(look).filter((k) => k !== 'rgb')), pick(look, Object.keys(look).filter((k) => k !== 'rgb'))); assert.equal(got[1].wb_mode, 'daylight');
  assert.equal(C.fromText(`Try this:\n${long}\n  and again ${long}\n`).length, 1);
  assert.equal(lost(got[0], 'recipes').length, 0); assert.throws(() => C.recipesTxt(Array(101).fill(plain)), /100/); assert.throws(() => C.recipesTxt([]), /no recipes/);
  const film = C.note(plain); film.film = zlib.crc32('PORTRA400'); film.curve = [[0, 0], [255, 240]]; film.effect[0] = -3;
  const ff = C.look(C.readNote(C.writeNote(film)));
  assert.equal(C.FILMS[ff.from.om5.film], 'Portra 400'); assert.deepEqual(lost(ff, 'om3'), ['the film preset it is built on', 'tone curve', 'clarity']);
  assert.equal(readBank(filmsBin([ff])).films[0].glow, 0);   // a clarity below 0 is no glow there
}
{ // CAMERA.TXT of the camera's (recipe_file.h, which test_archive.c reads and writes too): opened and saved it is the same file, and an
  // edit changes that recipe only. "node tests/bank_test.cjs lines FILE" writes the header anew from "test_archive sample"
  const C = require('../looklab/photocode.js'), header = path.join(__dirname, '../omkit3/modules/cadcolor/tests/recipe_file.h');
  const text = (lines) => lines.join('\r\n') + '\r\n', save = (o) => Buffer.from(C.recipesTxt(o.films, o.own)).toString('latin1');
  const open = (t) => { const o = openFile(Buffer.from(t, 'latin1')); return { ...saved({ films: o.films, own: o.own }), camera: o.camera, note: o.note }; };
  const edited = (t) => {
    const o = open(t); assert.deepEqual([o.films.map((f) => f.name), o.own.mono.map((m) => m.name)], [['Portra 400', 'Night 9', 'Gold', 'A'], ['Red Filter', 'Bw 2']]);
    assert.deepEqual([o.films[2].file.fav, o.films[1].file.saved, o.own.mono[1].fav, o.own.save, o.note], [true, 4, true, 1, '']);
    o.films[0].contrast = 1; o.films.splice(2, 1); o.films.push({ ...plain, name: 'Lab', contrast: 2 }); o.own.mono.shift();
    return save(o);
  };
  if (process.argv[2] === 'lines') {
    const cam = fs.readFileSync(process.argv[3], 'latin1'), c = (name, t) => `static const char *const ${name}[]={\n${t.trimEnd().split('\r\n').map((l) => `    "${l.replace(/["\\?]/g, '\\$&')}",\n`).join('')}};\n`;
    fs.writeFileSync(header, `/* A CAMERA.TXT of the camera's and what LookLab makes of it: made by "node tests/bank_test.cjs lines FILE" from what\n * "test_archive sample" prints. Read by test_archive.c and tests/bank_test.cjs */\n${c('camera_file', cam)}${c('lab_file', edited(cam))}`, 'latin1');
  }
  const [cam, lab] = fs.readFileSync(header, 'latin1').split('lab_file').map((p) => text([...p.matchAll(/^ {4}"(.*)",$/gm)].map((m) => m[1].replace(/\\(.)/g, '$1'))));
  assert.equal(save(open(cam)), cam); assert.equal(edited(cam), lab); assert.equal(save(open(lab)), lab);
  // Studio's groups go through it, with a recipe's new name in them
  const g = open(cam); assert.equal(g.own.kept.length, 5); g.films[0].name = 'Holiday'; const gl = save(g);
  assert.ok(gl.includes('# Group Street\tRecipe: Holiday\tFilm: Tri-X 400\r\n') && gl.includes('# Group Empty\r\n') && gl.includes('# Off the lists\tFilm: Solarised\r\n') && !/Portra 400/.test(gl));
  assert.deepEqual([open(gl).own.kept.length, open(gl).note], [5, '']);
  assert.equal(save(open(cam.replace('# Edited', '# As it came Caduceus A: x\r\n# Edited'))), cam);    // a line of an older card's file, of no use now
  // a favourite that is edited stays one, but is new to the camera and has no mix any more
  const o = open(cam); o.films[1].file.fav = true; o.films[1].contrast = o.films[1].contrast ? 0 : 1; const l = save(o).split('\r\n'); assert.ok(/^\* Caduceus Night 9: /.test(l[7]) && l[8].startsWith('5* '));
  // damaged, cut short, later, empty, and typed by hand
  assert.match(open(cam.replace('3 Caduceus Portra 400: ', '3 Caduceus Portra 400: x')).note, /1 damaged line is left out/); assert.match(open(cam.slice(0, cam.indexOf('# End'))).note, /missing/);
  assert.match(open(cam.split('\r\n').filter((_, i) => i !== 9).join('\r\n')).note, /missing/);
  assert.throws(() => open(cam.replace('recipes 1', 'recipes 3')), /newer/); assert.throws(() => open('# notes\n'), /no recipes/);
  const hand = open('\xef\xbb\xbf' + cam.split('\r\n')[6].replace(/^\d+ /, '') + '\n'); assert.deepEqual([hand.films.length, hand.camera, hand.note, hand.own.save], [1, 'recipes', '', 0]);
  // LookLab's starters are the release's IMPORT.TXT
  const loaded = fs.readFileSync(path.join(header, '../../IMPORT.TXT'), 'latin1'), lines = (t) => t.trimEnd().split('\r\n').sort();
  assert.deepEqual(lines(save({ films: starters(library), own: starterOwn() })), lines(loaded)); assert.equal(save(open(loaded)), loaded);
  assert.equal(require('node:child_process').execFileSync(process.execPath, [path.join(__dirname, '../tools/mkstarters.cjs')], { encoding: 'latin1' }), fs.readFileSync(path.join(header, '../starters_file.h'), 'latin1'));
}
console.log('ok');
