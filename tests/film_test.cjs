// A film in a line, a recipe as tables and a film as sliders (looklab/filmpack.js, tables.js, sliders.js), run by tests/test_formats.py.
// "node tests/film_test.cjs lines" writes omkit3/modules/cadcolor/tests/film_lines.h anew: a made-up film, recipes, and the check sum of the
// tables each gives. test_film.c holds the camera's code against the same numbers
const assert = require('node:assert/strict'), fs = require('node:fs'), path = require('node:path');
const lab = (f) => require(path.join(__dirname, '../looklab', f)), I = lab('isp.js'), T = lab('tables.js'), S = lab('sliders.js'), K = lab('filmpack.js'), C = lab('photocode.js'), PRESETS = lab('presets.js');
const header = path.join(__dirname, '../omkit3/modules/cadcolor/tests/film_lines.h');

const raw = { m: [140, -8, -4, 6, 118, 4, -2, 12, 118], cb: 130, cr: 164, gamma: Array.from({ length: 768 }, (_, i) => Math.round(4095 * ((i & 255) / 255) ** (0.45 + 0.03 * (i >> 8)))), tone: Array.from({ length: 256 }, (_, i) => Math.round(1023 * (i / 255) ** 1.1)),
  sec: I.H0.map((h, s) => ({ h0: h, hw: I.HW[s], add: [40 * (s % 5 - 2), 300 * (s % 3 - 1), 20 * (s % 4 - 1)], ph: [0, 1, 2].map(() => I.HUE64[s]), pc: [0, 1, 2].map((k) => Array.from({ length: 16 }, (_, n) => Math.min(63, n * (4 - k)))), py: Array(16).fill(63) })) };
const block = I.writeBlock(raw), film = { name: 'Made up', block, mono: false, rgb: 0x3366cc, ...S.fit(block) };
let seed = 11; const rnd = (lo, hi) => { seed = (Math.imul(seed, 1103515245) + 12345) >>> 0; return lo + (seed >>> 16) % (hi - lo + 1); };
function recipe(k) {
  const n = C.empty(), fill = (key, lo, hi, every = 1) => { n[key] = n[key].map(() => (rnd(0, every) ? 0 : rnd(lo, hi))); };
  n.name = `Test ${k}`; n.hasCells = true;
  if (k) { fill('hue', -7, 7); fill('light', -7, 7); fill('mix', -7, 7); fill('bw', -7, 7); fill('rgb', -10, 10); fill('cells', -2, 2); fill('csat', -20, 10); fill('balance', -5, 5); fill('grade', -1, 0); n.grade[6] = rnd(-5, 5); n.grade[7] = rnd(0, 35); n.grade[8] = rnd(0, 10); n.tints = [rnd(0, 11), rnd(0, 10), rnd(0, 11), rnd(0, 10), rnd(0, 11), rnd(0, 10)]; }
  if (k % 3 === 2) n.curve = [[0, rnd(0, 40)], [60, rnd(40, 90)], [180, rnd(150, 220)], [255, rnd(225, 255)]];
  if (k % 4 !== 1) { n.film = K.idOf(block); n.parts = [k < 4 ? 0 : rnd(0, 15)]; }
  return n;
}
const LINES = Array.from({ length: 24 }, (_, k) => C.writeNote(recipe(k)));
const sum = (l) => { const n = C.readNote(l); return I.crc32(T.build(n, n.film ? block : null)); };

if (process.argv[2] === 'lines') {
  const q = (s) => `"${s.replace(/["\\?]/g, '\\$&').replace(/(.{1,150}(?<!\\))(?=.)/g, '$1"\n    "')}"`;
  fs.writeFileSync(header, `/* Made by "node tests/film_test.cjs lines": a film as LookLab packs it, the tables under sliders alone (LookLab's own curves), recipes\n * and the CRC-32 of the tables LookLab makes of each. Read by test_film.c and tests/film_test.cjs */\nstatic const char film_line[] =\n    ${q(K.line(film))};\nstatic const char stock_line[] =\n    ${q(K.line({ name: 'Stock', block: T.STOCK }))};\nstatic const struct { const char *line; u32 crc; } film_recipes[] = {\n${LINES.map((l) => `    {${q(l)}, 0x${sum(l).toString(16)}u},`).join('\n')}\n};\n`, 'latin1');
}
{ // there and back, and what is not whole is refused
  const line = K.line(film), got = K.readLine(line);
  assert.deepEqual([got.name, got.id, got.mono, got.rgb, got.sliders], ['Made up', K.idOf(block), false, 0x3366cc, film.sliders]); assert.deepEqual(got.block, block);
  assert.equal(K.readLine(line.slice(0, -5)), null); assert.equal(K.readLine(line.replace('Made', 'Mode')), null); assert.equal(K.readLine('# Film x'), null);
  const text = fs.readFileSync(header, 'latin1').replace(/"\n {4}"/g, ''); assert.ok(text.includes(line.replace(/["\\?]/g, '\\$&')), 'film_lines.h is old: node tests/film_test.cjs lines');
  LINES.forEach((l) => assert.ok(text.includes(`0x${sum(l).toString(16)}u`), l));
}
{ // OMKit's films: every one whole, an untouched recipe is the film to the byte, and each part's sliders come close to it
  const far = (a, b, x) => { const p = I.readBlock(a), q = I.readBlock(b); return x.reduce((s, c) => s + I.de2000(I.lab(I.rgb(p, c, [0, 0, 0], false)), I.lab(I.rgb(q, c, [0, 0, 0], false))), 0) / x.length; }, x = S.colours();
  assert.equal(PRESETS.length, 32);
  for (const p of PRESETS) {
    const at = p.indexOf(' '), f = K.readLine(p.slice(at + 1)), id = I.crc32(Uint8Array.from(p.slice(0, at), (c) => c.charCodeAt(0))), n = C.empty(); assert.equal(C.FILMS[id], f.name); n.film = id;
    assert.deepEqual(T.build(n, f.block), f.block);
    for (const part of S.EACH) { const o = C.copy(n); if (!S.open(o, f, part)) continue; assert.ok(far(f.block, T.build(o, f.block), x) < 3, `${f.name} ${part}`); S.close(o, P2(o)); assert.deepEqual(o, n); }
  }
  function P2(o) { return o.parts[0]; }
  // a fit of our own is about as good as tools/filmfit's
  const f = K.readLine(PRESETS.find((p) => p.startsWith('PORTRA400 ')).slice(10)), got = S.fit(f.block); assert.equal(got.sliders.parts, 15); assert.ok(Math.max(...Object.values(got.off)) < 1.5, JSON.stringify(got.off));
}
{ // a recipe on a film in LookLab: read, shown, a part opened by an edit and closed again, written back with its film
  const F = lab('films.js'), { P } = T, portra = F.presets().find((f) => f.name === 'Portra 400'), r = F.recipe(portra.id); assert.ok(F.filmOf(r).sliders.parts === 15 && r.hue.every((v) => !v));
  const was = C.line(r), see = F.shown(r); assert.ok(see.cells.slice(0, 12).some(Boolean) && see.curve.length === 8); assert.equal(C.line(r), was);
  F.edit(r, P.SHIFTS, (n) => { n.hue[3] = 5; }); assert.equal(r.hue[3], 5); assert.deepEqual(r.sat, see.cells.slice(0, 12)); assert.equal(C.note(r).parts[0], P.SHIFTS); assert.ok(!C.note(r).curve.length);
  F.close(r, P.SHIFTS); assert.equal(C.line(r), was); assert.equal(C.line(C.look(r.start)), was);
  const id = F.addLine(K.line(film)), own = F.recipe(id); assert.equal(id, film.id || K.idOf(block)); assert.equal(F.addLine(K.line(film).slice(0, -5)), 0);
  const text = Buffer.from(C.recipesTxt([r, own], undefined, F.lines([r, own]))).toString('latin1'), back = C.readRecipes(text); assert.match(text, /^# Caduceus recipes 2, save 0\r\n# Film Made up: /); assert.deepEqual(back.films, [K.line(film)]); assert.equal(F.idOf(back.looks[1]), id);
  assert.match(Buffer.from(C.recipesTxt([r], undefined, F.lines([r]))).toString('latin1'), /^# Caduceus recipes 1, /); assert.deepEqual(F.lines([r], [id]), [K.line(film)]);      // OMKit's need no line; one that came stays
  const flat = F.flat(r); assert.ok(!F.idOf(flat) && flat.sat.some(Boolean) && F.idOf(r) === portra.id);          // for another camera
  F.presets().forEach((f) => assert.equal(F.refused(f.film().block), '')); assert.equal(F.refused(T.STOCK), ''); { const b = block.slice(); b[2376 + 51] = 64; assert.match(F.refused(b), /weights/); assert.throws(() => F.fromBlock('x', b), /would not take/); }
  const isp = I.writeFile('x', block); assert.equal(F.fromBlock('Again', I.readFile(isp).block), id);
  const many = Array.from({ length: F.CARRY + 1 }, (_, k) => { const b = block.slice(); b[40] = k; return F.recipe(F.add({ name: `F${k}`, block: b, sliders: null, mono: false })); }); assert.throws(() => F.lines(many), /room for/);
}
{ // the preview: nothing set leaves a photo as it is, a film and its sliders look alike in it
  const V = lab('preview.js'), F = lab('films.js'), src = { width: 16, height: 16, data: Uint8ClampedArray.from({ length: 1024 }, (_, i) => (i % 4 === 3 ? 255 : (i * 37) & 255)) }, out = { data: new Uint8ClampedArray(1024) };
  V.paint(src, out, V.change(C.empty(), null)); assert.deepEqual(out.data, src.data);
  const r = F.recipe(F.number('PORTRA400')), at = V.change(C.note(r), F.filmOf(r).block), by = V.change(F.shown(r), F.filmOf(r).block), c = [0.6, 0.4, 0.3], far = (a, b) => I.de2000(I.lab(V.colour(a, c)), I.lab(b ? V.colour(b, c) : c));
  assert.ok(far(at) > 2 && far(at, by) < 2.5, `${far(at)} ${far(at, by)}`);
}
console.log('ok');
