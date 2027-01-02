// A film's colour tables in a line of text (docs/FORMATS.md, "A film in the file"): what a recipe made on a LUT carries in
// a recipe file, so that it is one thing with its white balance, grain and the rest, and what LookLab holds OMKit's presets in.
// Nothing is lost: the camera unpacks the same 5064 bytes (omkit3/modules/cadcolor/filmpack.c).
'use strict';

(function (root) {
const ISPM = typeof module !== 'undefined' ? require('./isp.js') : ISP, CODE = typeof module !== 'undefined' ? require('./photocode.js') : PhotoCode;
const WORDS = 2532, VERSION = 1, LONG = 15, MOST = 1600;     // MOST: bytes of one packed film
const run = (at, n, step = 1) => Array.from({ length: n }, (_, k) => at + k * step);
// The block's 16-bit words as rows whose values run on from each other; `high`: weights, which use their upper byte alone
const ROWS = (() => {
  const rows = [run(0, 4), run(4, 12), run(1040, 4)];
  for (let c = 0; c < 3; c++) rows.push(run(16 + 256 * c, 256));
  rows.push(run(784, 256));
  for (let f = 0; f < 12; f++) rows.push(run(1044 + f, 12, 12));
  const plain = rows.length, w = (s, p) => run(1188 + 112 * s + 16 * p, 16);
  for (let s = 0; s < 12; s++) for (const p of [0, 2, 4]) rows.push(w(s, p));
  for (const p of [1, 3, 5]) for (let s = 0; s < 12; s++) rows.push(w(s, p));
  for (let s = 0; s < 12; s++) rows.push(w(s, 6));
  return rows.map((at, k) => ({ at, high: k >= plain }));
})();
// The sliders that stand for the film (omkit3 filmfit.h), a row each: parts and Saturation, mix, hue, light, saturation, black and white, R G B, curve
const SLIDERS = [['head', 2], ['mix', 6], ['hue', 12], ['light', 12], ['cell', 12], ['bw', 2], ['rgb', 15], ['curve', 8]];

const zig = (v) => (v < 0 ? -2 * v - 1 : 2 * v), zag = (v) => (v & 1 ? -(v + 1) / 2 : v / 2);
const wrap = (v) => ((v + 32768) & 65535) - 32768;
const steps = (v, order) => { let d = v; for (let o = 0; o < order; o++) d = d.map((x, i) => wrap(i ? x - d[i - 1] : x)); return d; };
const costs = (d, k) => d.reduce((n, v) => { const q = zig(v) >> k; return n + (q >= LONG ? LONG + 17 : q + 1 + k); }, 0);

function pack(block, { sliders = null, mono = false, rgb = 0x9a9ca4 } = {}) {
  const v = new DataView(block.buffer, block.byteOffset, block.byteLength), bits = []; let last = [];
  if (block.length !== 2 * WORDS) throw new Error('These are not the colour tables of an OM-5 film.');
  const put = (x, n) => { while (n--) bits.push(Math.floor(x / 2 ** n) & 1); };
  const row = (list) => {                                  // 2 bits: 0 to 2 differences of differences, 3 as the row before; 4 bits: the plain bits of each
    if (list.length === last.length && list.every((x, i) => x === last[i])) { put(3, 2); return; }
    last = list; let best = null;
    for (let o = 0; o < 3; o++) { const d = steps(list, o); for (let k = 0; k < 16; k++) { const c = costs(d, k); if (!best || c < best.c) best = { c, o, k, d }; } }
    put(best.o, 2); put(best.k, 4);
    for (const x of best.d) { const z = zig(x), q = z >> best.k; if (q >= LONG) { put(2 ** LONG - 1, LONG); put(z, 17); } else { put(2 ** (q + 1) - 2, q + 1); put(z & (1 << best.k) - 1, best.k); } }
  };
  put(VERSION, 4); put(mono ? 1 : 0, 1); put(sliders ? 1 : 0, 1); put(rgb, 24); put(idOf(block), 32);
  if (sliders) for (const [key, n] of SLIDERS) { const list = key === 'head' ? [sliders.parts, sliders.sat] : key === 'curve' ? sliders.curve.map((x) => (x << 24) >> 24) : sliders[key]; if (list.length !== n) throw new Error(key); row([...list]); }
  const high = ROWS.every((r) => !r.high || r.at.every((a) => !(block[2 * a]))); put(high ? 1 : 0, 1);
  for (const r of ROWS) row(r.at.map((a) => (r.high && high ? v.getInt8(2 * a + 1) : v.getInt16(2 * a, true))));
  const out = []; for (let i = 0; i < bits.length; i += 8) out.push(Array.from({ length: 8 }, (_, k) => bits[i + k] || 0).reduce((a, x) => a * 2 + x, 0));
  return Uint8Array.from(out);
}

/** { block, sliders or null, mono, rgb }, or null where it is not whole */
function unpack(b) {
  let at = 0, good = true, last = []; const end = 8 * b.length;
  const get = (n) => { let x = 0; for (; n--; at++) { if (at >= end) good = false; x = x * 2 + (b[at >> 3] >> (7 - (at & 7)) & 1); } return x; };
  const row = (n) => {
    const o = get(2); if (o === 3) { if (last.length !== n) good = false; return last; }
    const k = get(4), d = [];
    for (let i = 0; i < n && good; i++) { let q = 0; while (q < LONG && get(1)) q++; d.push(zag(q === LONG ? get(17) : q * 2 ** k + get(k))); }
    for (let j = 0; j < o; j++) for (let i = 1; i < d.length; i++) d[i] = wrap(d[i] + d[i - 1]);
    return last = d;
  };
  if (get(4) !== VERSION) return null;
  const mono = !!get(1), has = get(1), rgb = get(24), id = get(32); let sliders = null;
  if (has) { sliders = {}; for (const [key, n] of SLIDERS) { const list = [...row(n)]; if (key === 'head') [sliders.parts, sliders.sat] = list; else sliders[key] = key === 'curve' ? list.map((x) => x & 255) : list; } }
  const high = get(1), block = new Uint8Array(2 * WORDS), v = new DataView(block.buffer);
  for (const r of ROWS) { const list = row(r.at.length); if (!good) return null; r.at.forEach((a, i) => v.setInt16(2 * a, r.high && high ? list[i] * 256 : list[i], true)); }
  return good && end - at < 8 && id === idOf(block) ? { id, block, sliders, mono, rgb } : null;
}

/** The number a recipe names a carried film with: of its tables alone, so the same LUT is the same film on every card */
const idOf = (block) => ISPM.crc32(block) || 1;
const TAG = '# Film ';
/** film: { name, block, sliders, mono, rgb } */
const line = (f) => TAG + CODE.sealed(f.name, pack(f.block, f));
function readLine(text) {
  if (!text.startsWith(TAG)) return null;
  const got = CODE.unsealed(text.slice(TAG.length), MOST + 2), f = got && unpack(got.bytes);
  return f && { name: got.name, ...f };
}

const api = { pack, unpack, idOf, line, readLine, TAG, MOST };
if (typeof module !== 'undefined') module.exports = api; else root.FilmPack = api;
})(typeof window !== 'undefined' ? window : globalThis);
