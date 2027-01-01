// LookLab's LUT import (looklab/isp.js, fit.js, lut.js), run by tests/test_formats.py. The LUT here is made up
const assert = require('node:assert/strict');
const I = require('../looklab/isp.js'), F = require('../looklab/fit.js'), L = require('../looklab/lut.js');
const near = (a, b, by) => a.forEach((v, k) => assert.ok(Math.abs(v - b[k]) <= by, `${a} is not ${b}`));
const cube = (fn, n = 9, head = '') => { const out = [`TITLE "Made up"`, head, `LUT_3D_SIZE ${n}`]; for (let b = 0; b < n; b++) for (let g = 0; g < n; g++) for (let r = 0; r < n; r++) out.push(fn([r, g, b].map((v) => v / (n - 1))).join(' ')); return out.join('\r\n'); };

{ // the file
  const same = L.parse(cube((c) => c, 5, '#LUMIXPHOTOSTYLE STD')), log = L.parse(cube((c) => c, 2, '#LUMIXPHOTOSTYLE VLOG'));
  assert.deepEqual([same.title, same.size, same.base, log.base, L.parse(cube((c) => c, 2)).base], ['Made up', 5, 'picture', 'vlog', '']);
  near(L.sample(same, [0.13, 0.5, 0.91]), [0.13, 0.5, 0.91], 1e-6); near(L.sample(same, [-1, 2, 0]), [0, 1, 0], 0);
  const axes = L.parse(cube(([r, g, b]) => [g, b, r], 3)); near(L.sample(axes, [0.1, 0.4, 0.8]), [0.4, 0.8, 0.1], 1e-6);      // red runs fastest
  for (const [text, why] of [['LUT_1D_SIZE 4', /1D/], ['hello', /not a 3D/], ['LUT_3D_SIZE 2\n0 0 0', /not whole/], ['LUT_3D_SIZE 2\n0 x 0', /Line 2/], ['LUT_3D_SIZE 1e9', /size/], ['0 0 0', /before the size/]]) assert.throws(() => L.parse(text), why);
}
{ // what a LUT takes: the makers' own numbers for black, middle grey and 90 % white
  for (const [id, want] of Object.entries({ vlog: [128, 433, 602], slog3: [95, 420, 598], flog2: [95, 400, 570], logc: [95, 400, 572] })) { near([0, 0.18, 0.9].map((v) => 1023 * L.BASES[id].log(v)), want, 1); near(I.apply(L.BASES[id].to, [1, 1, 1]), [1, 1, 1], 2e-3); }
  for (const c of [[0.2, 0.5, 0.7], [1, 1, 1], [0, 0, 0], [0.9, 0.3, 0.2]]) near(L.picture(L.light(c)), c, 1e-6);
  // one LUT over the other, each at its strength, as a Lumix does it
  const dark = L.parse(cube((c) => c.map((v) => v / 2), 2)), light = L.parse(cube((c) => c.map((v) => 0.5 + v / 2), 2)), f = L.maker({ base: 'picture', layers: [{ lut: dark, amount: 40 }, { lut: light, amount: 70 }] });
  near(f(L.light([0.5, 0.5, 0.5])), Array(3).fill(0.4 + 0.7 * (0.7 - 0.4)), 1e-6);
}
{ // a posted recipe
  const r = L.recipe('Photo Style: Standard\nContrast: -1\nHighlights: +2\nShadows: −3\nSaturation: 0\nGrain: LOW\nSharpness: -3\nNR: -5\nWhite Balance: AWB (A:3 M:2)\nLUT 1: One by someone\nLUT 1 Opacity: 40%\nLUT 2: Two');
  assert.deepEqual(r, { mode: 'auto', settings: { contrast: -1, highlights: 2, shadows: -3, saturation: 0 }, names: ['One', 'Two'], amounts: [40, 100], wb: [3, -2], grain: 1, sharpness: -3 });
  assert.equal(L.recipe('hello'), null);
}
{ // the colour stage: these colours are OMKit's own (ispkit's run_state) for the same made-up tables
  const raw = { m: [140, -8, -4, 6, 118, 4, -2, 12, 118], cb: 130, cr: 164, gamma: Array.from({ length: 768 }, (_, i) => Math.round(4095 * ((i & 255) / 255) ** (0.45 + 0.03 * (i >> 8)))), tone: Array.from({ length: 256 }, (_, i) => Math.round(1023 * (i / 255) ** 1.1)),
    sec: I.H0.map((h, s) => ({ h0: h, hw: I.HW[s], add: [40 * (s % 5 - 2), 300 * (s % 3 - 1), 20 * (s % 4 - 1)], ph: [0, 1, 2].map(() => I.HUE64[s]), pc: [0, 1, 2].map((k) => Array.from({ length: 16 }, (_, n) => Math.min(63, n * (4 - k)))), py: Array(16).fill(63) })) };
  const block = I.writeBlock(raw), t = I.readBlock(block), want = [[0.1491, 0.1965, 0.0941], [0.5422, 0.3191, 0.2124], [0.2913, 0.4389, 0.7028], [0.7093, 0.697, 0.6849], [0.1377, 0.5604, 0.3183], [0.9288, 0.5087, 0.7679]];
  [[0.02, 0.05, 0.01], [0.3, 0.1, 0.05], [0.1, 0.2, 0.6], [0.5, 0.5, 0.5], [0.02, 0.4, 0.1], [0.9, 0.2, 0.7]].forEach((x, k) => near(I.rgb(t, x), want[k], 2e-3));
  const file = I.writeFile('Made up', block), back = I.readFile(file); assert.equal(back.name, 'Made up'); assert.deepEqual(back.block, block);
  file[200] ^= 1; assert.throws(() => I.readFile(file), /damaged/);
}
{ // the whole way: a look with turned hues, a lifted black and softer colours; and a black and white one
  const mild = ([r, g, b]) => { const y = 0.3 * r + 0.59 * g + 0.11 * b; return [r, g, b].map((v, c) => 0.05 + 0.9 * (y + 0.8 * (v - y)) + 0.04 * [1, 0, -1][c] * Math.sin(Math.PI * y)); }, grey = ([r, g, b]) => Array(3).fill(0.5 * r + 0.4 * g + 0.1 * b);
  const photo = new Uint8ClampedArray(4 * 125); for (let i = 0; i < 125; i++) photo.set([i % 5, (i / 5 | 0) % 5, i / 25 | 0].map((v) => 50 + 40 * v), 4 * i);
  for (const [fn, mono] of [[mild, ''], [grey, 'neutral']]) {
    const look = { base: 'picture', layers: [{ lut: L.parse(cube(fn)), amount: 100 }] }, got = F.fit(L.target(look)), c = L.closeness([photo], L.wanted(look), L.camera(got.block));
    assert.equal(got.mono, mono); assert.ok(c.mean < 1.2, `${mono || 'colour'}: ${JSON.stringify(c)}`);
  }
}
console.log('ok');
