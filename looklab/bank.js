// The look files of the other two Caduceus cameras, for LookLab: read, and written back.
//   OM-3 (androidfanman/caduceus-om3, docs/FORMATS.md): FILMS.BIN (firmware v0.41 or later), or LOOKS.BIN on its own
//   E-P7 (cakelesscoder/caduceus-ep7, tools/ep7_looks_bin.py and docs/LOOK_FORMAT_V4.md): LOOKS.BIN, versions 3 and 4
// Written from those two projects' format notes. The camera's reader of the same files is
// omkit3/modules/cadcolor/lookbank.c; both take a value to mean the same thing (docs/FORMATS.md, "Looks from other cameras").
//
// A look here is app.js's, with more settings where the file has them: blacks, whites, balance, glow, clarity, halation,
// grain, split [shadow colour, strength 0..10, highlight colour, strength], rgb (15 curve points in the OM-3's steps) and
// mix (hue and strength for red, green, blue), iso (the film's own ISO: 0 none, or a number of ISO_LIST). A clarity below 0 is the OM-5's alone. `from` keeps the bytes the look was read from: a setting nobody changed is
// written back exactly as it was, with everything LookLab has no control for.
'use strict';

(function (root) {
const KELVINS = [2000, 2050, 2100, 2150, 2200, 2250, 2300, 2350, 2400, 2450, 2500, 2550, 2600, 2650, 2700, 2750, 2800, 2900,
  3000, 3100, 3200, 3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4200, 4400, 4600, 4800, 5000, 5200, 5400, 5600, 5800,
  6000, 6200, 6400, 6600, 6800, 7000, 7400, 7800, 8200, 8600, 9000, 9400, 9800, 10000, 11000, 12000, 13000, 14000];
const NAME_MAX = 12, OM3_LEN = 1632, OM3_LOOKS = 20, OM3_NAMES = 1312, CURVES_LEN = 432, ISO_LEN = 176, EP7_LOOKS = 32;
// The OM-3's stills list and what its files call each ISO (settings 6 / 1701): L80, L100, then 200 to 102400 in thirds
const ISO_LIST = [80, 100, 200, 250, 320, 400, 500, 640, 800, 1000, 1250, 1600, 2000, 2500, 3200, 4000, 5000, 6400, 8000, 10000, 12800, 16000, 20000, 25600,
  32000, 40000, 51200, 64000, 80000, 102400];
const isoCode = (n) => (n === 80 ? 1194 : n === 100 ? 1280 : 1536 + Math.floor(256 * (ISO_LIST.indexOf(n) - 2) / 3));
const MORE = { iso: 0, border: 0, blacks: 0, whites: 0, balance: 0, glow: 0, clarity: 0, halation: 0, grain: 0, split: [0, 0, 0, 0], rgb: Array(15).fill(0), mix: Array(6).fill(0) };

function crc32(...parts) {
  let c = 0xffffffff;
  for (const p of parts) for (const x of p) { c ^= x; for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xedb88320 : c >>> 1; }
  return (c ^ 0xffffffff) >>> 0;
}
const s8 = (b) => (b > 127 ? b - 256 : b), nib = (n) => (n > 7 ? n - 16 : n), hold = (v, lo, hi) => Math.max(lo, Math.min(hi, v));
const half = (v) => (v < 0 ? -Math.floor(-v + 0.5) : Math.floor(v + 0.5)) || 0;      // to the nearest, halves away from 0
const view = (b) => new DataView(b.buffer, b.byteOffset, b.byteLength);
const magic = (b) => (b.length < 4 ? '' : String.fromCharCode(...b.subarray(0, 4)));
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
const need = (ok, what) => { if (!ok) throw new Error(what); };
const within = (v, n) => need(Math.abs(v) <= n, 'The file has a value out of its range.');

// A name of up to 15 characters in the 12 of the OM-5 and the E-P7 (lookbank.c lb_name)
function shortName(name) {
  let s = name.replace(/@/g, '?').replace(/ +$/, '');
  if (s.length <= NAME_MAX) return s;
  const at = s.lastIndexOf(' ');
  if (at > 0) {
    if (s.length - 1 <= NAME_MAX) s = s.slice(0, at) + s.slice(at + 1);
    else { const tail = s.slice(at), room = NAME_MAX - tail.length; if (room > 0) s = s.slice(0, room).replace(/(?!^) +$/, '') + tail; }
  }
  return s.slice(0, NAME_MAX);
}
const nameAt = (b, at, room) => { let s = ''; for (let i = 0; i < room && b[at + i]; i++) { need(b[at + i] >= 32 && b[at + i] < 127, 'The file has a bad name.'); s += String.fromCharCode(b[at + i]); } return s; };
const tint = (c, s) => (!s ? [0, 0] : s < 0 ? [(c + 6) % 12, -s] : [c, s]);

// ---------------------------------------------------------------- OM-3
const OM3_WB = ['auto', 'daylight', 'shade', 'cloudy', 'kelvin', 'kelvin', 'auto', 'kelvin', 'auto', 'auto', 'auto', 'auto', 'kelvin'];
const OM3_WB_K = { 4: 3000, 5: 4000, 7: 5500 };
const nearK = (k) => KELVINS.reduce((a, b) => (Math.abs(b - k) < Math.abs(a - k) ? b : a));
const b11 = (v) => { const lo = ((((v + 5) % 11) + 11) % 11) - 5; return [lo, (v - lo) / 11]; };

// One record (64 bytes) and its curves entry (16 bytes after the check, or null) as a look's settings, without the name
function om3Look(r, c) {
  const g = (i) => s8(r[i]), arr = (at) => Array.from({ length: 12 }, (_, i) => g(at + i)), code = (v) => (v < 0 ? -2 * v - 1 : 2 * v);
  const fx = g(47), mode = g(61) + 11 * g(62), k = 2000 + 100 * (g(59) + 11 * g(60) + 60);
  for (let i = 0; i < 12; i++) { within(g(i), 7); within(g(12 + i), 7); within(g(24 + i), 5); }
  for (const i of [37, 38, 39, 40, 44, 45, 46]) within(g(i), 7);
  for (const i of [43, 47, 54, 56, 57, 58]) within(g(i), 5);
  within(g(41), 2); within(g(42), 2);
  need(r[36] < 2 && r[51] < 4 && g(52) >= -5 && g(52) <= 2 && r[53] < 12 && r[55] < 12 && mode >= 0 && mode < 13 && (mode < 12 || (k >= 2000 && k <= 14000)),
    'The file has a value out of its range.');
  const f = { hue: arr(0), light: arr(12), sat: arr(24), wb: r[36] ? [g(37), g(38)] : null, contrast: g(41), sharpness: g(52) || g(42), shading: g(43),
    shadows: g(44), midtones: g(45), highlights: g(46), wb_mode: OM3_WB[mode], blacks: g(39), whites: g(40), balance: g(58),
    glow: fx < 0 ? -fx : 0, clarity: fx > 0 ? fx : 0, halation: Math.max(0, g(57)), grain: r[51],
    split: [...tint(r[53], code(g(54))), ...tint(r[55], code(g(56)))], rgb: Array(15).fill(0), mix: Array(6).fill(0) };
  if (f.wb_mode === 'kelvin') f.kelvin = nearK(OM3_WB_K[mode] || k);
  if (c) {
    f.rgb = f.rgb.map((_, i) => nib((c[i >> 1] >> (i & 1 ? 4 : 0)) & 15));
    f.mix = f.mix.map((_, i) => s8(c[8 + i]));
    if (c[15]) f.only = 'om3';                               // Channel Swap: no other camera has it
  }
  return f;
}

function curvesOk(b) {
  if (!b || b.length !== CURVES_LEN || magic(b) !== 'OM3K') return false;
  const v = view(b); return [1, 2].includes(v.getUint16(4, true)) && v.getUint16(6, true) === CURVES_LEN && v.getUint16(12, true) === OM3_LOOKS && v.getUint32(8, true) === crc32(b.subarray(12));
}

function isoOk(b) {
  if (!b || b.length !== ISO_LEN || magic(b) !== 'OMPI') return false;
  const v = view(b);
  if (v.getUint16(4, true) !== 1 || v.getUint16(6, true) !== ISO_LEN || v.getUint16(12, true) !== OM3_LOOKS || v.getUint16(14, true) || v.getUint32(8, true) !== crc32(b.subarray(12))) return false;
  for (let j = 0; j < OM3_LOOKS; j++) { const x = v.getUint16(20 + 8 * j, true); if (v.getUint16(22 + 8 * j, true) || (x && !ISO_LIST.some((n) => isoCode(n) === x))) return false; }
  return true;
}

function readOM3(b, curves, isos) {
  const v = view(b);
  need(b.length === OM3_LEN && v.getUint32(4, true) === OM3_LEN && v.getUint16(12, true) === 1 && v.getUint16(14, true) === OM3_LOOKS, 'The OM-3 file is damaged (length).');
  need(v.getUint32(8, true) === crc32(b.subarray(12)), 'The OM-3 file is damaged (checksum).');
  const films = [], cv = curvesOk(curves) ? curves : null, iv = isoOk(isos) ? view(isos) : null;
  for (let j = 0; j < OM3_LOOKS; j++) {
    const r = b.subarray(32 + 64 * j, 96 + 64 * j), long = nameAt(b, OM3_NAMES + 16 * j, 15);
    if (!long && !r.subarray(0, 57).some((x, i) => x && i !== 50)) continue;
    const e = cv && cv.subarray(32 + 20 * j, 52 + 20 * j), c = e && view(e).getUint32(0, true) === crc32(r) ? e.subarray(4) : null;
    films.push({ name: shortName(long) || `Look ${j + 1}`, ...om3Look(r, c),
      iso: iv && iv.getUint32(16 + 8 * j, true) === crc32(r) ? ISO_LIST.find((n) => isoCode(n) === iv.getUint16(20 + 8 * j, true)) || 0 : 0, from: { om3: { name: long, rec: [...r], curve: c ? [...c] : null } } });
  }
  return films;
}

function om3Record(f) {
  f = { ...f, clarity: Math.max(0, f.clarity) };
  const base = f.from && f.from.om3, r = Uint8Array.from(base ? base.rec : Array(64).fill(0)), c = Uint8Array.from((base && base.curve) || Array(16).fill(0));
  const was = base ? om3Look(r, base.curve && c) : {}, kept = (...keys) => !!base && keys.every((k) => same(was[k], f[k]));
  const put = (at, x) => { r[at] = x & 255; }, code = (s) => (s & 1 ? -(s + 1) / 2 : s / 2);
  if (!base) r[50] = 1;                                      // as a look made on the OM-3: no lens shading correction over it
  for (let i = 0; i < 12; i++) { put(i, hold(f.hue[i], -5, 5)); put(12 + i, hold(f.light[i], -5, 5)); put(24 + i, f.sat[i]); }
  if (!kept('wb')) { const [a, g] = f.wb || [0, 0]; put(36, a || g ? 1 : 0); put(37, a); put(38, g); }
  put(39, f.blacks); put(40, f.whites); put(41, f.contrast);
  if (!kept('sharpness')) { put(42, 0); put(52, f.sharpness); }
  put(43, f.shading); put(44, f.shadows); put(45, f.midtones); put(46, f.highlights);
  if (!kept('glow', 'clarity')) put(47, f.glow ? -f.glow : f.clarity);
  if (!kept('grain')) { put(51, f.grain); c[14] = 0; }
  if (!kept('split')) { put(53, f.split[0]); put(54, code(f.split[1])); put(55, f.split[2]); put(56, code(f.split[3])); }
  if (!kept('halation')) put(57, f.halation);
  put(58, f.balance);
  if (!kept('wb_mode', 'kelvin')) {                          // a look without a mode is a daylight film; "camera's" is the OM-3's Auto
    const m = f.wb_mode === 'kelvin' ? 12 : f.wb_mode === 'camera' ? 0 : Math.max(0, OM3_WB.indexOf(f.wb_mode || 'daylight'));
    const [kl, kh] = b11(m === 12 ? Math.round((f.kelvin - 2000) / 100) - 60 : 0), [ml, mh] = b11(m);
    put(59, kl); put(60, kh); put(61, ml); put(62, mh);
  }
  if (!kept('rgb')) for (let i = 0; i < 16; i++) c[i >> 1] = (c[i >> 1] & (i & 1 ? 0x0f : 0xf0)) | (((f.rgb[i] || 0) & 15) << (i & 1 ? 4 : 0));
  if (!kept('mix')) f.mix.forEach((x, i) => { c[8 + i] = x & 255; });
  const name = base && base.name && shortName(base.name) === f.name ? base.name : f.name;
  return { r, c, name };
}

// LOOKS.BIN, CURVES.BIN and, when a look has an ISO, FILMISO.BIN of the looks, in one FILMS.BIN
function filmsBin(films) {
  need(films.length >= 1 && films.length <= OM3_LOOKS, `1 to ${OM3_LOOKS} films`);
  const isos = films.some((f) => f.iso), at = isos ? 68 : 48, out = new Uint8Array(at + OM3_LEN + CURVES_LEN + (isos ? ISO_LEN : 0)), looks = out.subarray(at, at + OM3_LEN), curves = out.subarray(at + OM3_LEN, at + OM3_LEN + CURVES_LEN), iso = out.subarray(at + OM3_LEN + CURVES_LEN);
  const text = (b, o, s) => { for (let i = 0; i < s.length; i++) b[o + i] = s.charCodeAt(i); }, v = view(out), l = view(looks), k = view(curves);
  text(out, 0, 'OMFS'); v.setUint16(4, 1, true); v.setUint16(6, isos ? 3 : 2, true);
  text(out, 8, 'LOOKS.BIN'); v.setUint32(20, at, true); v.setUint32(24, OM3_LEN, true);
  text(out, 28, 'CURVES.BIN'); v.setUint32(40, at + OM3_LEN, true); v.setUint32(44, CURVES_LEN, true);
  if (isos) { text(out, 48, 'FILMISO.BIN'); v.setUint32(60, at + OM3_LEN + CURVES_LEN, true); v.setUint32(64, ISO_LEN, true); }
  text(looks, 0, 'OM3P'); l.setUint32(4, OM3_LEN, true); l.setUint16(12, 1, true); l.setUint16(14, OM3_LOOKS, true);
  let version = 1;
  films.forEach((f, j) => {
    const { r, c, name } = om3Record({ ...MORE, ...f });
    looks.set(r, 32 + 64 * j); text(looks, OM3_NAMES + 16 * j, name);
    if (c.some((x) => x)) { k.setUint32(32 + 20 * j, crc32(r), true); curves.set(c, 36 + 20 * j); if (c[14] || c[15]) version = 2; }
    if (f.iso) { need(ISO_LIST.includes(f.iso), `${f.name}: not an ISO the OM-3 has.`); view(iso).setUint16(20 + 8 * j, isoCode(f.iso), true); }
  });
  l.setUint32(8, crc32(looks.subarray(12)), true);
  text(curves, 0, 'OM3K'); k.setUint16(4, version, true); k.setUint16(6, CURVES_LEN, true); k.setUint16(12, OM3_LOOKS, true); k.setUint32(8, crc32(curves.subarray(12)), true);
  if (isos) { const x = view(iso); text(iso, 0, 'OMPI'); x.setUint16(4, 1, true); x.setUint16(6, ISO_LEN, true); x.setUint16(12, OM3_LOOKS, true);
    for (let j = 0; j < OM3_LOOKS; j++) x.setUint32(16 + 8 * j, crc32(looks.subarray(32 + 64 * j, 96 + 64 * j)), true);   // each entry's look, as LookLab for the OM-3
    x.setUint32(8, crc32(iso.subarray(12)), true); }
  return out;
}

function parts(b) {
  const v = view(b), n = b.length >= 8 && v.getUint16(4, true) === 1 ? v.getUint16(6, true) : 0, out = {};
  need(n >= 1 && n <= 16 && b.length >= 8 + 20 * n, 'The FILMS.BIN is damaged.');
  for (let i = 0; i < n; i++) {
    const o = 8 + 20 * i, at = v.getUint32(o + 12, true), size = v.getUint32(o + 16, true);
    need(at >= 8 + 20 * n && at + size <= b.length, 'The FILMS.BIN is damaged.');
    out[nameAt(b, o, 12)] = b.subarray(at, at + size);
  }
  return out;
}

// ---------------------------------------------------------------- E-P7
const MIX_NEXT = [2, 5, 1], MIX_PREV = [4, 0, 3];            // where a colour's column has its two entries among m01 m02 m10 m12 m20 m21

function ep7Look(r, e) {
  const g = (i) => s8(r[i]), arr = (at, k = 1) => Array.from({ length: 12 }, (_, i) => k * g(at + i) || 0), tone = r[32] === 1;
  for (let i = 0; i < 12; i++) { within(g(i), 7); within(g(12 + i), 7); }
  for (const [i, n] of [[26, 7], [27, 7], [30, 5], ...(tone ? [[33, 5], [34, 5], [35, 7], [36, 7], [37, 7]] : [])]) within(g(i), n);
  need(r[25] < 2 && r[28] < 4 && r[29] < 6 && r[32] < 2 && r[47] < 5 && (r[45] === 1 ? r[46] === 2 : r[45] === 0 && [1, 3].includes(r[46] & ~4)), 'The file has a value out of its range.');
  const sat = !tone ? arr(33) : r[44] === 1 ? Array.from({ length: 12 }, (_, i) => nib((r[38 + (i >> 1)] >> (i & 1 ? 4 : 0)) & 15)) : Array(12).fill(0);
  sat.forEach((x) => within(x, 5));
  const split = !r[60] && r[45] === 0 ? [r[61], r[62]].map((x) => { need((x & 15) < 12 && Math.abs(nib(x >> 4)) < 6, 'The file has a value out of its range.'); return tint(x & 15, 2 * nib(x >> 4)); }).flat() : [0, 0, 0, 0];
  const strong = r[29], f = { hue: arr(0, -1), light: arr(12), sat, wb: r[25] ? [g(26), g(27)] : null, contrast: 0, sharpness: 0, shading: g(30),
    shadows: tone ? g(37) : 0, midtones: tone ? g(36) : 0, highlights: tone ? g(35) : 0, blacks: tone ? g(33) : 0, whites: tone ? g(34) : 0,
    balance: 0, glow: r[28] === 1 ? strong : 0, clarity: r[28] === 3 ? strong : 0, halation: r[28] === 2 || (r[28] === 1 && (r[47] === 1 || r[47] === 2)) ? strong : 0,
    grain: 0, split, rgb: Array(15).fill(0), mix: Array(6).fill(0) };
  if (e) {
    need(e[0] < 8 && [...e.subarray(1, 7)].every((x) => Math.abs(s8(x)) <= 64), 'The file has a value out of its range.');
    for (let i = 0; i < 3; i++) {
      const a = s8(e[1 + MIX_NEXT[i]]), p = s8(e[1 + MIX_PREV[i]]);
      f.mix[2 * i] = hold(half((a - p) / 8), -7, 7); f.mix[2 * i + 1] = hold(half(-(a + p) / 8), -7, 7);
    }
  }
  if (r[45] === 1) f.only = 'ep7';                           // monochrome: Studio keeps those apart, the OM-3 has none
  return f;
}

function readEP7(b) {
  const v = view(b), n = b.length >= 128 ? v.getUint16(24, true) : 0, ver = n ? v.getUint16(4, true) : 0, end = 64 + 64 * n;
  need(n >= 1 && n <= EP7_LOOKS && (ver === 3 || ver === 4) && v.getUint16(6, true) === 64 && v.getUint16(26, true) === 64 && v.getUint32(12, true) === 64 * n && b.length === end + (ver === 4 ? 16 * n : 0),
    'The E-P7 file is damaged, or older than version 3.');
  need(v.getUint32(16, true) === crc32(b.subarray(0, 16), b.subarray(20, end)) && (ver === 3 || v.getUint32(32, true) === crc32(b.subarray(end))), 'The E-P7 file is damaged (checksum).');
  return Array.from({ length: n }, (_, j) => {
    const r = b.subarray(64 + 64 * j, 128 + 64 * j), e = ver === 4 ? b.subarray(end + 16 * j, end + 16 * j + 16) : null, long = nameAt(r, 48, r[60] ? 15 : 12);
    need(long, 'The file has a bad name.');
    return { name: shortName(long), ...ep7Look(r, e), from: { ep7: { name: long, rec: [...r], ext: e ? [...e] : null } } };
  });
}

function ep7Record(f) {
  f = { ...f, clarity: Math.max(0, f.clarity) };
  const base = f.from && f.from.ep7, r = Uint8Array.from(base ? base.rec : Array(64).fill(0)), e = Uint8Array.from((base && base.ext) || Array(16).fill(0));
  const was = base ? ep7Look(r, base.ext && e) : {}, kept = (...keys) => !!base && keys.every((k) => same(was[k], f[k]));
  const put = (at, x) => { r[at] = x & 255; };
  if (!base) { r[31] = 2; r[46] = 1; }
  for (let i = 0; i < 12; i++) { put(i, -f.hue[i]); put(12 + i, f.light[i]); }
  if (!kept('wb')) { put(25, f.wb ? 1 : 0); put(26, f.wb ? f.wb[0] : 0); put(27, f.wb ? f.wb[1] : 0); }
  if (!kept('glow', 'halation', 'clarity')) {                // one effect a look there; its red glow is a halo with glow
    const type = f.glow ? 1 : f.halation ? 2 : f.clarity ? 3 : 0;
    put(28, type); put(29, f.glow || f.halation || f.clarity); put(47, type === 1 && f.halation ? 1 : 0);
  }
  put(30, f.shading);
  if (!kept('sat', 'shadows', 'midtones', 'highlights', 'blacks', 'whites')) {
    r.fill(0, 32, 45); r[32] = 1; r[44] = 1; r[46] = 1 | (r[46] & 4);
    put(33, hold(f.blacks, -5, 5)); put(34, hold(f.whites, -5, 5)); put(35, f.highlights); put(36, f.midtones); put(37, f.shadows);
    f.sat.forEach((x, i) => { r[38 + (i >> 1)] |= (x & 15) << (i & 1 ? 4 : 0); });
  }
  if (!kept('split') || base.name !== f.name) {
    if (!base || base.name !== f.name) { r.fill(0, 48, 64); for (let i = 0; i < f.name.length; i++) r[48 + i] = f.name.charCodeAt(i); }
    for (const [at, k] of [[61, 0], [62, 2]]) { const s = Math.ceil(f.split[k + 1] / 2); r[at] = s ? f.split[k] | s << 4 : 0; }
  }
  if (!kept('mix')) for (let i = 0; i < 3; i++) { const h = f.mix[2 * i], s = f.mix[2 * i + 1]; e[1 + MIX_NEXT[i]] = (4 * (h - s)) & 255; e[1 + MIX_PREV[i]] = (4 * (-h - s)) & 255; }
  return { r, e };
}

function ep7Bin(films) {
  const n = films.length; need(n >= 1 && n <= EP7_LOOKS, `1 to ${EP7_LOOKS} films`);
  const recs = films.map((f) => ep7Record({ ...MORE, ...f })), v4 = recs.some(({ e }) => e.some((x) => x)), end = 64 + 64 * n;
  const out = new Uint8Array(end + (v4 ? 16 * n : 0)), v = view(out);
  recs.forEach(({ r, e }, j) => { out.set(r, 64 + 64 * j); if (v4) out.set(e, end + 16 * j); });
  out.set([0x45, 0x50, 0x37, 0x42]); v.setUint16(4, v4 ? 4 : 3, true); v.setUint16(6, 64, true); v.setUint32(8, 1100, true); v.setUint32(12, 64 * n, true);
  out.set([0x5d, 0xd9, 0xaf, 0x16], 20); v.setUint16(24, n, true); v.setUint16(26, 64, true); v.setUint32(28, 0x68068776, true);   // firmware and layout marks the E-P7 asks for
  if (v4) { v.setUint32(32, crc32(out.subarray(end)), true); v.setUint16(36, 16, true); }
  v.setUint32(16, crc32(out.subarray(0, 16), out.subarray(20, end)), true);
  return out;
}

// ---------------------------------------------------------------- all of them
// What a look loses in each file, in words; null: the look can't be in that file at all
function lost(f, target) {
  f = { ...MORE, ...f };
  if (f.only && f.only !== target) return null;
  const out = [], say = (on, what) => { if (on) out.push(what); };
  if (target === 'recipes') return out;                      // whole recipes (photocode.js)
  say(f.iso && target !== 'om3', 'ISO'); say(f.border, 'border');
  const n = f.from && f.from.om5;
  if (n) {                                                   // a recipe from a photo: what only the OM-5 has
    say(n.film, 'the film preset it is built on'); say(n.curve.length, 'tone curve'); say(n.grade.some(Boolean), 'colour grade'); say(n.tints[3], 'midtone tint');
    say(n.gnd[0], 'graduated ND'); say(n.art.some(Boolean), 'art effect');
  }
  if (target === 'om5') {
    say(f.blacks || f.whites, 'blacks and whites'); say(f.split[1] || f.split[3], 'split tint'); say(f.glow, 'glow'); say(f.clarity, 'clarity'); say(f.halation, 'halation');
    say(f.grain, 'grain'); say(f.rgb.some(Boolean), 'RGB curves'); say(f.mix.some(Boolean), 'colour mix'); say(f.sharpness < -2, 'sharpness below -2');
  } else if (target === 'om3') {
    say([...f.hue, ...f.light].some((v) => Math.abs(v) > 5), 'hue or lightness past 5'); say((f.glow && f.clarity) || f.clarity < 0, 'clarity');
  } else {
    say(f.contrast, 'contrast'); say(f.sharpness, 'sharpness'); say(f.grain, 'grain'); say(f.rgb.some(Boolean), 'RGB curves'); say((f.split[1] || f.split[3]) && f.balance, 'tint balance');
    say(['shade', 'cloudy', 'kelvin'].includes(f.wb_mode), 'white balance mode'); say(Math.abs(f.blacks) > 5 || Math.abs(f.whites) > 5, 'blacks or whites past 5');
    say(f.clarity && (f.glow || f.halation || f.clarity < 0), 'clarity');
  }
  return out;
}

// A look file of any of the three cameras but ours: { films, camera }; null when it is neither of theirs
function readBank(buf) {
  const b = new Uint8Array(buf), m = magic(b);
  if (m === 'OMFS') { const p = parts(b); need(p['LOOKS.BIN'] && magic(p['LOOKS.BIN']) === 'OM3P', 'No looks in this FILMS.BIN.'); return { films: readOM3(p['LOOKS.BIN'], p['CURVES.BIN'], p['FILMISO.BIN']), camera: 'om3' }; }
  if (m === 'OM3P') return { films: readOM3(b, null, null), camera: 'om3' };
  if (m === 'EP7B') return { films: readEP7(b), camera: 'ep7' };
  return null;
}

root.LookBank = { KELVINS, readBank, filmsBin, ep7Bin, lost, shortName, MORE, ISO_LIST };
if (typeof module !== 'undefined') module.exports = root.LookBank;
})(typeof globalThis !== 'undefined' ? globalThis : this);
