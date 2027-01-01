// A recipe as the OM-5's colour tables: what CADCOLOR publishes for it (omkit3/modules/cadcolor: film_put in cadcolor.c, colmap.c, film.c
// and the curve of recipemix.c, in their whole numbers), so that a film, a LUT and sliders are one thing in LookLab as in the camera.
// A recipe is a note as photocode.js has it. What lies under a recipe without a film is the camera's own gamma and tone. Those are
// OM's and are not here: STOCK's are our own curves, a few numbers each, within 3 of 255 of them.
'use strict';

(function (root) {
const I = typeof module !== 'undefined' ? require('./isp.js') : ISP;
const P = { COLOUR: 1, SAT: 2, TONE: 4, SHIFTS: 8, ALL: 15 };      // film.h enum film_part
const CURVE_IN = [0, 16, 40, 72, 112, 160, 208, 255];              // filmfit.c ff_in
const M_AT = 8, G_AT = 32, T_AT = 1568, S_AT = 2088, W_AT = 2376, FIELD = { hue: 18, chroma: 20, luma: 22 };
const q = (a, b) => Math.trunc(a / b), any = (v) => v.some(Boolean), clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);
const half7 = (t) => (t >= 0 ? (t + 64) >> 7 : -((-t + 64) >> 7));
const view = (b) => new DataView(b.buffer, b.byteOffset, b.byteLength);

const STOCK = (() => {
  const A = 0.8558, B = 1.9054, K = 0.04973, full = (1 + K) ** (1 / B);
  const gamma = Array.from({ length: 256 }, (_, i) => { const x = i / 255; return Math.round(4095 * full * x ** A / (x ** (A * B) + K) ** (1 / B)); });
  const tone = Array.from({ length: 256 }, (_, i) => Math.min(1023, Math.round(4 * i - (i > 194 && i < 254 ? 23 * Math.sin(Math.PI * (i - 194) / 60) : 0))));
  // A Colour Profile's step on one of the twelve colours grows with the colour's strength up to 3/8 of the range and is gone at 2/3
  const strength = Array.from({ length: 16 }, (_, n) => { const c = 42.5 * n; return Math.min(63, Math.round(Math.min(c / 6, (683 - c) / 4.67))); });
  return I.writeBlock({ m: [128, 0, 0, 0, 128, 0, 0, 0, 128], gamma: [...gamma, ...gamma, ...gamma], tone, cb: 158, cr: 200,
    sec: I.H0.map((h, s) => ({ h0: h, hw: I.HW[s], cw: 680, yw: 0, add: [0, 0, 0], ph: [0, 1, 2].map(() => I.HUE64[s]), pc: [0, 1, 2].map(() => strength), py: Array(16).fill(63) })) });
})();

// ---------------------------------------------------------------- the freeform curve (recipemix.c rc_*)
const lin = (v) => q(v * 1023 + 127, 255);
function curveAt(c, x) {
  const n = c.length; if (n < 2) return x;
  if (x <= lin(c[0][0])) return lin(c[0][1]); if (x >= lin(c[n - 1][0])) return lin(c[n - 1][1]);
  const X = c.map((p) => lin(p[0])), Y = c.map((p) => lin(p[1])), d = []; let k = 0;
  for (let i = 0; i + 1 < n; i++) d.push(q((Y[i + 1] - Y[i]) * 256, X[i + 1] - X[i]));
  while (x >= X[k + 1]) k++;
  const h = X[k + 1] - X[k], slope = (i) => {
    if (i === 0 || i === n - 1) return d[i ? n - 2 : 0];
    if (d[i - 1] < 0 !== d[i] < 0 || !d[i - 1] || !d[i]) return 0;
    const most = 3 * Math.min(Math.abs(d[i - 1]), Math.abs(d[i])); return clamp(q(d[i - 1] + d[i], 2), -most, most);
  };
  const m0 = q(h * slope(k), 256), m1 = q(h * slope(k + 1), 256), t = q((x - X[k]) * 4096, h), t2 = q(t * t, 4096), t3 = q(t2 * t, 4096), dy = Y[k + 1] - Y[k], a = dy * (x - X[k]);
  return clamp(Y[k] + q(q(a, h) * 4096 + q((a % h) * 4096, h) + (3 * t2 - 2 * t3 - t) * dy + (t3 - 2 * t2 + t) * m0 + (t3 - t2) * m1, 4096), 0, 1023);
}

// ---------------------------------------------------------------- the twelve colours and the mix (colmap.c)
const LIGHT = [0, 25, 50, 100, 150, 200, 250, 300], hueField = (v) => -1000 * v, lightField = (v) => Math.sign(v) * LIGHT[Math.abs(v)];
const OF_SECTOR = [0, 2, 4, 6, 8, 10, 1, 3, 5, 7, 9, 11];
// A saturation step of the camera's own, up and down, in the order of its sectors (51 = 0.05 of the chroma in a film's)
const SAT_UP = [45, 45, 45, 46, 56, 48, 45, 48, 40, 46, 75, 80], SAT_DOWN = [72, 74, 62, 47, 74, 48, 72, 92, 48, 47, 48, 48];
function mixMatrix(mix) {
  const f = Array(9).fill(0);
  for (let j = 0; j < 3; j++) { const h = mix[2 * j], s = mix[2 * j + 1]; f[3 * ((j + 1) % 3) + j] = 4 * (h - s); f[3 * ((j + 2) % 3) + j] = 4 * (-h - s); }
  for (let i = 0; i < 3; i++) f[4 * i] = 128 - f[3 * i + (i + 1) % 3] - f[3 * i + (i + 2) % 3];
  return f;
}

// ---------------------------------------------------------------- tints, grade, black and white point, R G B curves over the gamma (colmap.c)
const COS64 = [64, 63, 60, 55, 49, 41, 32, 22, 11, 0, -11, -22, -32, -41, -49, -55, -60, -63, -64, -63, -60, -55, -49, -41, -32, -22, -11, 0, 11, 22, 32, 41, 49, 55, 60, 63];
const tintAt = (pos, c) => COS64[((6 - pos - 12 * c) % 36 + 36) % 36], GRADE_LUM = 20, RGB_STEP = 24;
function toneDeltas(n) {
  const d = [0, 1, 2].map(() => new Int32Array(256)), { tints, grade } = n, t = [], lum = [], blend = clamp(grade[6], -5, 5), balance = clamp(n.balance[0], -5, 5), cc = 128 - 16 * balance;
  for (let z = 0; z < 3; z++) { const s = tints[2 * z + 1]; t.push([0, 1, 2].map((c) => (s > 0 ? s * tintAt(3 * tints[2 * z] + grade[z], c) >> 1 : 0))); lum.push(grade[3 + z] * GRADE_LUM); }
  const tg = [0, 1, 2].map((c) => (grade[8] > 0 ? grade[8] * tintAt(grade[7], c) >> 1 : 0)), glum = grade[9] * GRADE_LUM, bb = 20 * n.bw[0], ww = -20 * n.bw[1];
  for (let i = 0; i < 256; i++) {
    const u = i - 128, v = !balance ? u : i < cc ? q((i - cc) * 128, cc) : q((i - cc) * 128, 256 - cc), x2 = v * v, x4 = x2 * x2 >> 14;
    const w = blend >= 0 ? x2 + q((Math.abs(v) * 128 - x2) * blend, 5) : x2 + q((x4 - x2) * -blend, 5), gl = q(i * (255 - i) * 1008, 1000) * glum >> 14, e = v < 0 ? 0 : 2;
    for (let c = 0; c < 3; c++) d[c][i] = (w * (t[e][c] + lum[e]) + (16384 - w) * (t[1][c] + lum[1]) >> 14) + tg[c] + gl - ((u < 0 ? bb : ww) * u >> 5);
  }
  for (let c = 0; c < 3; c++) {
    const o = n.rgb.slice(5 * c, 5 * c + 5); if (!any(o)) continue;
    for (let i = 0; i < 256; i++) { const k = i >> 6, r = q((i - 64 * k) * 4096, k < 3 ? 64 : 63), s = (r * r >> 12) * (3 * 4096 - 2 * r) >> 12; d[c][i] += (o[k] * (4096 - s) + o[k + 1] * s) * RGB_STEP >> 12; }
  }
  return d;
}

// ---------------------------------------------------------------- settings over a film's tables (film.c)
function filmMatrix(v, m) {
  const f = Array.from({ length: 9 }, (_, k) => v.getInt16(M_AT + 2 * k, true));
  for (let r = 0; r < 3; r++) {
    const row = [0, 1, 2].map((c) => half7(f[3 * r] * m[c] + f[3 * r + 1] * m[3 + c] + f[3 * r + 2] * m[6 + c])), want = half7([0, 1, 2].reduce((s, k) => s + f[3 * r + k] * (m[3 * k] + m[3 * k + 1] + m[3 * k + 2]), 0));
    row[r] += want - row[0] - row[1] - row[2]; row.forEach((x, c) => v.setInt16(M_AT + 2 * (3 * r + c), x, true));
  }
}
const POINT = [193, 888, 2167];
function filmTone(v, cells) {                              // Contrast, Highlights, Midtones, Shadows: cells 12 to 15
  const move = [cells[15] - 3 * cells[12], cells[14], cells[13] + 3 * cells[12]], px = [0], dy = [0]; if (!any(move)) return;
  POINT.forEach((p, k) => { const g = (i) => v.getUint16(G_AT + 512 + 2 * i, true), i = p >> 4, f = p & 15, a = q(g(i) * (16 - f) + g(i + 1) * f, 16); if (a > px[px.length - 1] && a < 4096) { px.push(a); dy.push(move[k] * 20); } });
  px.push(4096); dy.push(0);
  for (let j = 0, k = 0, prev = 0; j < 256; j++) {
    const x = 16 * j; while (k + 2 < px.length && x >= px[k + 1]) k++;
    const r = q((x - px[k]) * 1024, px[k + 1] - px[k]), s = Math.floor(r * r * (3072 - 2 * r) / 1048576);
    prev = Math.max(prev, clamp(dy[k] + ((dy[k + 1] - dy[k]) * s >> 10) + v.getUint16(T_AT + 2 * j, true), 0, 1023)); v.setUint16(T_AT + 2 * j, prev, true);
  }
}
const COLOUR_AT = [14108, 12197, 10194, 8101, 5643, 2185, 32404, 28945, 26578, 24121, 20116, 17840];
function atHue(list, h) {
  const at = (COLOUR_AT[0] + 32768 - h) % 32768;
  for (let k = 0, a = 0, b; k < 12; k++, a = b) { b = k < 11 ? (COLOUR_AT[0] + 32768 - COLOUR_AT[k + 1]) % 32768 : 32768; if (at < b) return list[k] + q((list[(k + 1) % 12] - list[k]) * (at - a), b - a); }
  return list[0];
}
function addOp(v, field, chroma, e, limit) {
  if (!e) return;
  const a = v.getInt16(field, true), s = Array.from({ length: 16 }, (_, n) => a * v.getInt16(chroma + 2 * n, true) + e * 1024 * n), k = Math.min(limit, q(Math.max(...s.map(Math.abs)) + 16382, 16383));
  v.setInt16(field, k, true); s.forEach((x, n) => v.setInt16(chroma + 2 * n, clamp(k ? q(x, k) : 0, -16383, 16383), true));
}
function filmSectors(v, n) {
  const sat = n.cells.slice(0, 12); if (!any(n.hue) && !any(n.light) && !any(sat)) return;
  const vh = n.hue.map(hueField), vl = n.light.map(lightField), vs = sat.map((x) => 51 * x);
  for (let r = 0; r < 12; r++) {
    const rec = S_AT + 24 * r, prof = W_AT + 224 * r, h = (v.getUint16(rec, true) + (v.getUint16(rec + 2, true) >> 1)) % 32768;
    addOp(v, rec + FIELD.chroma, prof + 32, atHue(vs, h), 1023); addOp(v, rec + FIELD.hue, prof + 96, atHue(vh, h), 16383); addOp(v, rec + FIELD.luma, prof + 160, atHue(vl, h), 1023);
  }
}

/** The block a recipe gives. n: a note; film: its film's block, null none (or not known); stock: the tables under the sliders */
function build(n, film, stock = STOCK) {
  const b = stock.slice(), v = view(b), parts = film ? n.parts[0] : P.ALL, mix = mixMatrix(n.mix);
  const keep = (part, from, to) => { if (!(parts & part)) b.set(film.subarray(from, to), from); };
  keep(P.COLOUR, M_AT, M_AT + 18); keep(P.SAT, 28, 32); keep(P.TONE, G_AT, T_AT + 512); keep(P.SHIFTS, 2080, film ? film.length : 0);
  if (parts & P.COLOUR) mix.forEach((x, k) => v.setInt16(M_AT + 2 * k, x, true)); else if (any(n.mix)) filmMatrix(v, mix);
  if (n.csat[0]) for (const at of [28, 30]) v.setUint16(at, Math.min(1023, q(v.getUint16(at, true) * (20 + n.csat[0]) + 10, 20)), true);
  if (parts & P.SHIFTS) OF_SECTOR.forEach((c, r) => { const rec = S_AT + 24 * r, s = n.cells[c]; v.setInt16(rec + FIELD.hue, hueField(n.hue[c]), true); v.setInt16(rec + FIELD.luma, lightField(n.light[c]), true); v.setInt16(rec + FIELD.chroma, s * (s > 0 ? SAT_UP : SAT_DOWN)[r], true); });
  else filmSectors(v, n);
  filmTone(v, n.cells);
  if (n.curve.length) for (let i = 0; i < 256; i++) v.setUint16(T_AT + 2 * i, curveAt(n.curve, Math.min(1023, v.getUint16(T_AT + 2 * i, true))), true);
  const d = toneDeltas(n);
  for (let c = 0; c < 3; c++) for (let i = 0; i < 256; i++) { const at = G_AT + 512 * c + 2 * i, x = Math.min(4095, v.getUint16(at, true)); v.setUint16(at, clamp(x + d[c][x >> 4], 0, 4095), true); }
  return b;
}

const api = { STOCK, P, CURVE_IN, build, curveAt, lin };
if (typeof module !== 'undefined') module.exports = api; else root.Tables = api;
})(typeof window !== 'undefined' ? window : globalThis);
