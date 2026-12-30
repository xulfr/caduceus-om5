// LookLab's reader and writer of the OM-3's and E-P7's look files (looklab/bank.js), run by tests/test_formats.py
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');
const { readBank, filmsBin, ep7Bin, lost, shortName, ISO_LIST } = require('../looklab/bank.js');
const { looksBin, readLooks, forStudioBin } = require('../looklab/app.js');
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
    const films = library.slice(i, i + 20).map((f) => ({ ...forStudioBin(f) })), keys = ['name', 'sat', 'light', 'shadows', 'midtones', 'highlights', 'shading'];
    const cut = (f) => ({ ...pick(f, keys), light: f.light.map((v) => Math.max(-5, Math.min(5, v))) });
    assert.deepEqual(readBank(filmsBin(films)).films.map((f) => pick(f, keys)), films.map(cut));
    assert.deepEqual(readBank(ep7Bin(films)).films.map((f) => pick(f, [...keys, 'hue'])), films.map((f) => pick(f, [...keys, 'hue'])));
  }
}
{ // an OM-3 look for STUDIO.BIN: held to what it can have
  const f = readBank(filmsBin([look])).films[0], back = readLooks(looksBin([forStudioBin(f)]))[0];
  assert.deepEqual([back.sharpness, back.kelvin, back.hue[0]], [-2, 7400, 5]);
  assert.ok(lost(f, 'om5').includes('glow'));
}
assert.deepEqual(['Kodachrome 64', 'Ektachrome E100', 'CineStill 800T', 'Portra 400', 'A@B', 'Averyverylongone'].map(shortName),
  ['Kodachrome64', 'Ektachr E100', 'CineSti 800T', 'Portra 400', 'A?B', 'Averyverylon']);
assert.equal(readBank(Buffer.from('OM5F')), null);
console.log('ok');
