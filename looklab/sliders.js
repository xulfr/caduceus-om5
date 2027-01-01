// A film as sliders (omkit3 D341, D410): its tables are four parts, each the film's own to the byte until it is edited; then the
// sliders take over, set to what the film does there. OMKit's presets have their values from tools/filmfit; a LUT's are worked out
// here, the same way: whole steps, one slider after the other, whatever brings the colours closer.
'use strict';

(function (root) {
const node = typeof module !== 'undefined', I = node ? require('./isp.js') : ISP, T = node ? require('./tables.js') : Tables, F = node ? require('./fit.js') : Fit, CODE = node ? require('./photocode.js') : PhotoCode;
const { P, CURVE_IN } = T, EACH = [P.COLOUR, P.SAT, P.TONE, P.SHIFTS], GOOD = 3, GREY = 1.2;     // a part further off than this has no values; GREY: the same
// for a black and white film's weights, where a miss shows more (TRIXHC, 1.4 here, is 3.6 off on strong colours)
const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v), zero = (n) => Array(n).fill(0);

// ---------------------------------------------------------------- a recipe's parts (filmfit.c)
/** Opens the parts of n's film that are still the film's and have values: what n sets goes over them. The parts opened */
function open(n, film, parts) {
  const f = film && film.sliders; if (!f) return 0;
  if (film.mono && parts & (P.COLOUR | P.SAT)) parts |= P.COLOUR | P.SAT;      // grey is made by either
  parts &= f.parts & ~n.parts[0];
  const add = (to, v, m, at = 0) => v.forEach((x, i) => { to[at + i] = clamp(to[at + i] + x, -m, m); });
  if (parts & P.COLOUR) add(n.mix, f.mix, 7);
  if (parts & P.SAT) n.csat[0] = Math.min(10, Math.trunc(((20 + f.sat) * (20 + n.csat[0]) + 10) / 20) - 20);
  if (parts & P.TONE) {
    add(n.bw, f.bw, 7); add(n.rgb, f.rgb, 10); const own = n.curve;
    n.curve = CURVE_IN.map((x, i) => [x, own.length ? Math.trunc((T.curveAt(own, T.lin(f.curve[i])) * 255 + 511) / 1023) : f.curve[i]]);
  }
  if (parts & P.SHIFTS) { add(n.hue, f.hue, 7); add(n.light, f.light, 7); add(n.cells, f.cell, 5); }
  n.parts[0] |= parts; return parts;
}
const copy = (n) => JSON.parse(JSON.stringify(n));
/** n as its sliders show it, before any edit: every part that can be opened, opened */
const shown = (n, film) => { const o = copy(n); open(o, film, P.ALL); return o; };
/** A part back to the film's own, exact: what was set there goes */
function close(n, parts) {
  if (parts & P.COLOUR) n.mix = zero(6); if (parts & P.SAT) n.csat = [0];
  if (parts & P.TONE) { n.bw = zero(2); n.rgb = zero(15); n.curve = []; n.cells.fill(0, 12, 16); }
  if (parts & P.SHIFTS) { n.hue = zero(12); n.light = zero(12); n.cells.fill(0, 0, 12); }
  n.parts[0] &= ~parts;
}

// ---------------------------------------------------------------- the values for a film's tables
// A few hundred colours: what photos hold most of (the fitter's cells), greys, the chart, and strong colours all round the wheel
function colours() {
  const all = F.colours(), cells = all.x.map((x, i) => [x, all.w[i]]).slice(729 + 8 * 24 + 64), x = cells.sort((a, b) => b[1] - a[1]).slice(0, 320).map((c) => c[0]);
  for (let k = 0; k < 16; k++) x.push(I.light(Array(3).fill(0.18 * 2 ** (k * 0.75 - 7.5))));
  F.chart().forEach((c) => x.push(I.light(c)));
  for (let h = 0; h < 12; h++) for (const l of [0.3, 0.55, 0.75]) for (const s of [0.35, 0.7]) { const a = s * Math.min(l, 1 - l), f = (k) => { const q = (k + h) % 12; return l - a * Math.max(-1, Math.min(q - 3, 9 - q, 1)); }; x.push(I.light([f(0), f(8), f(4)].map(I.decode))); }
  return x;
}
// Distance with the weights of CIEDE2000's oldest relative: plain, quick, and it has no corners to get stuck in
function distance(t, set, most) {
  let sum = 0; const o = [0, 0, 0], l = [0, 0, 0];
  for (let i = 0; i < set.x.length; i++) {
    I.rgb(t, set.x[i], o, false); I.lab(o, l);
    const w = set.lab[i], C = set.c[i], dL = l[0] - w[0], dC = Math.hypot(l[1], l[2]) - C, a = l[1] - w[1], b = l[2] - w[2], dH = Math.max(0, a * a + b * b - dC * dC), e = Math.sqrt(dL * dL + (dC / (1 + 0.045 * C)) ** 2 + dH / (1 + 0.015 * C) ** 2);
    sum += e + 0.06 * e * e; if (sum > most) return Infinity;
  }
  return sum / set.x.length;
}
const mean = (t, set) => set.x.reduce((s, x, i) => s + I.de2000(set.lab[i], I.lab(I.rgb(t, x, [0, 0, 0], false))), 0) / set.x.length;

/** One part of film in place of its own. list: [array, index, lowest, highest, its rest] of the note; groups: [[place in list, step]...] */
function descend(make, set, list, groups, tick) {
  const COST = 0.006, n = set.x.length, rising = (c) => c.every((p, i) => !i || p[1] >= c[i - 1][1]);
  const get = ([a, k]) => (Array.isArray(a[k]) ? a[k][1] : a[k]), put = ([a, k], v) => { if (Array.isArray(a[k])) a[k][1] = v; else a[k] = v; };
  const extra = () => list.reduce((s, p) => s + (p[4] === null ? 0 : COST * Math.abs(get(p))), 0);
  let best = Infinity;
  const better = () => { if (list.some((p) => p[4] === null) && !rising(list.find((p) => p[4] === null)[0])) return false; const e = extra(), s = distance(make(), set, (best - e) * n) + e; if (s < best - 1e-6) { best = s; return true; } return false; };
  better();
  for (let sweep = 0; sweep < 30; sweep++) {
    const was = best;
    for (const p of list) for (const step of p[4] === null ? [1, -1, 4, -4, 12, -12] : [1, -1, 3, -3]) for (;;) { const v = get(p), to = v + step; if (to < p[2] || to > p[3]) break; put(p, to); if (!better()) { put(p, v); break; } }
    for (const g of groups) for (const sign of [1, -1]) for (;;) {
      const old = g.map(([k]) => get(list[k])), to = g.map(([, s], i) => old[i] + sign * s);
      if (to.some((v, i) => v < list[g[i][0]][2] || v > list[g[i][0]][3])) break;
      g.forEach(([k], i) => put(list[k], to[i])); if (!better()) { g.forEach(([k], i) => put(list[k], old[i])); break; }
    }
    if (tick) tick(Math.min(1, (sweep + 1) / 10));
    if (was - best < 0.002) break;
  }
  return best;
}

/** { sliders, off: { part: mean CIEDE2000 } } for a block; stock: the camera's own tables (tests have the real ones) */
function fit(block, { mono = false, stock = T.STOCK, tick = () => {} } = {}) {
  const film = I.readBlock(block), set = { x: colours() }, v = new DataView(block.buffer, block.byteOffset, block.byteLength), n = CODE.empty(), off = {};
  set.lab = set.x.map((x) => I.lab(I.rgb(film, x, [0, 0, 0], false))); set.c = set.lab.map((l) => Math.hypot(l[1], l[2]));
  const out = { parts: 0, sat: 0, mix: zero(6), hue: zero(12), light: zero(12), cell: zero(12), bw: zero(2), rgb: zero(15), curve: [...CURVE_IN] };
  const tables = (parts) => { n.parts = [parts]; return I.readBlock(T.build(n, block, stock)); };
  const values = (a, count, lo, hi, from = 0) => Array.from({ length: count }, (_, k) => [a, from + k, lo, hi, 0]), all = (from, count) => Array.from({ length: count }, (_, k) => [from + k, 1]);

  { // the tone: its curve begins where the greys say, then black, white and R G B
    const base = T.build(CODE.empty(), null, stock), own = I.readBlock(base), y = (t, x) => I.ycc(t, [x, x, x], [0, 0, 0], false)[0], greys = Array.from({ length: 1500 }, (_, i) => (i / 1499) ** 3), at = greys.map((g) => y(own, g));
    let low = 0; n.curve = CURVE_IN.map((x) => { let k = 0; for (let i = 1; i < at.length; i++) if (Math.abs(at[i] - x / 255) < Math.abs(at[k] - x / 255)) k = i; low = Math.max(low, clamp(Math.round(255 * y(film, greys[k])), 0, 255)); return [x, low]; });
    const list = [...values(n.curve, 8, 0, 255).map((p) => [...p.slice(0, 4), null]), ...values(n.bw, 2, -7, 7), ...values(n.rgb, 15, -10, 10)];
    const t = tables(P.TONE), make = () => { const f = I.readTone(T.build(n, block, stock)); t.gamma = f.gamma; t.tone = f.tone; return t; };
    descend(make, set, list, [all(0, 8), ...[0, 1, 2, 3, 4].map((k) => [[10 + k, 1], [15 + k, 1], [20 + k, 1]])], (p) => tick(0.45 * p));
    off[P.TONE] = mean(make(), set); out.curve = n.curve.map((p) => p[1]); out.bw = [...n.bw]; out.rgb = [...n.rgb];
    if (off[P.TONE] < GOOD) out.parts |= P.TONE; n.curve = []; n.bw = zero(2); n.rgb = zero(15);
  }
  { // the matrix as Colour Mix, the gains as Saturation
    const m = Array.from({ length: 9 }, (_, k) => v.getInt16(8 + 2 * k, true)), gains = stock[28] | stock[29] << 8, red = stock[30] | stock[31] << 8;
    out.sat = mono ? -20 : clamp(Math.round(((v.getUint16(28, true) / gains + v.getUint16(30, true) / red) / 2 - 1) * 20), -20, 10);
    if (!mono) for (let j = 0; j < 3; j++) { const x = m[3 * ((j + 1) % 3) + j], y = m[3 * ((j + 2) % 3) + j]; n.mix[2 * j] = clamp(Math.round((x - y) / 8), -7, 7) + 0; n.mix[2 * j + 1] = clamp(Math.round(-(x + y) / 8), -7, 7) + 0; }
    n.csat = [out.sat]; const t = tables(P.COLOUR | P.SAT), make = () => { t.m = I.readMatrix(T.build(n, block, stock)); return t; };
    descend(make, set, values(n.mix, 6, -7, 7), [[[1, 1], [3, 1], [5, 1]], ...[0, 2, 4].flatMap((k) => [[[k, 1], [k + 1, 1]], [[k, 1], [k + 1, -1]], [[k + 1, 1], [(k + 3) % 6, 1]]])], (p) => tick(0.45 + 0.1 * p));
    off[P.COLOUR] = mean(make(), set); out.mix = [...n.mix]; if (off[P.COLOUR] < (mono ? GREY : GOOD)) out.parts |= P.COLOUR | P.SAT; n.mix = zero(6); n.csat = [0];
  }
  if (!mono) { // the twelve colours
    const t = tables(P.SHIFTS), make = () => { const f = I.readSectors(T.build(n, block, stock)); t.sec = f; return t; };
    descend(make, set, [...values(n.hue, 12, -7, 7), ...values(n.light, 12, -7, 7), ...values(n.cells, 12, -5, 5)], [all(0, 12), all(12, 12), all(24, 12), ...Array.from({ length: 12 }, (_, k) => [[k, 1], [(k + 1) % 12, 1]])], (p) => tick(0.55 + 0.45 * p));
    off[P.SHIFTS] = mean(make(), set); out.hue = [...n.hue]; out.light = [...n.light]; out.cell = n.cells.slice(0, 12); if (off[P.SHIFTS] < GOOD) out.parts |= P.SHIFTS;
  }
  if (!(out.parts & P.TONE)) out.parts = 0;                // a tone no curve reaches (Solarised): nothing of it is worth opening
  tick(1); return { sliders: out, off };
}

const api = { open, shown, close, fit, copy, colours, mean, EACH };
if (node) module.exports = api; else root.Sliders = api;
})(typeof window !== 'undefined' ? window : globalThis);
