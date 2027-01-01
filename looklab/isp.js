// The OM-5 Mark II's colour stage, and the .ISP files that hold its tables (OMKit's film presets, and the LUTs LookLab
// imports). The model of the stage, its measured numbers and the file format are OMKit's: ported from apps/ispkit (model.py,
// camera.py, color.py, ispfile.py; necrostaz/omkit, Apache-2.0, Copyright 2026 The OMKit Authors), changed: a pixel at a time,
// the derivatives kept sparse, Cb and Cr gains apart.
//
// light after the camera's matrix (1 = 1.06 x the RAW's white) -> matrix -> gamma R G B -> Y Cb Cr with gains -> tone on Y
// -> twelve sectors in two banks -> the camera's own steps after them -> R G B 0..1, encoded as sRGB
'use strict';
const ISP = (() => {
  const TURN = 32768, BLOCK = 5064;
  // ---------------------------------------------------------------- colour
  const M709 = [0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750, 0.0193339, 0.1191920, 0.9503041];
  const WHITE = [0.95047, 1, 1.08883];
  const mul = (a, b) => { const o = new Array(9); for (let r = 0; r < 3; r++) for (let c = 0; c < 3; c++) o[3 * r + c] = a[3 * r] * b[c] + a[3 * r + 1] * b[3 + c] + a[3 * r + 2] * b[6 + c]; return o; };
  const inv = (m) => {
    const [a, b, c, d, e, f, g, h, i] = m, A = e * i - f * h, B = f * g - d * i, C = d * h - e * g, D = a * A + b * B + c * C;
    return [A, c * h - b * i, b * f - c * e, B, a * i - c * g, c * d - a * f, C, b * g - a * h, a * e - b * d].map((x) => x / D);
  };
  const apply = (m, x, o = [0, 0, 0]) => { const [p, q, r] = x; for (let k = 0; k < 3; k++) o[k] = m[3 * k] * p + m[3 * k + 1] * q + m[3 * k + 2] * r; return o; };
  const encode = (x) => (x <= 0 ? 0 : x >= 1 ? 1 : x <= 0.0031308 ? 12.92 * x : 1.055 * Math.pow(x, 1 / 2.4) - 0.055);
  const decode = (v) => (v <= 0 ? 0 : v >= 1 ? 1 : v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4));
  const E = 216 / 24389, KK = 24389 / 27, labf = (t) => (t > E ? Math.cbrt(t) : (KK * t + 16) / 116);
  function lab(rgb, o = [0, 0, 0]) {                       // of sRGB-encoded R G B
    const r = decode(rgb[0]), g = decode(rgb[1]), b = decode(rgb[2]);
    const x = labf((M709[0] * r + M709[1] * g + M709[2] * b) / WHITE[0]), y = labf(M709[3] * r + M709[4] * g + M709[5] * b), z = labf((M709[6] * r + M709[7] * g + M709[8] * b) / WHITE[2]);
    o[0] = 116 * y - 16; o[1] = 500 * (x - y); o[2] = 200 * (y - z); return o;
  }
  const RAD = Math.PI / 180;
  function de2000(p, q) {
    const P7 = 25 ** 7, Cm = (Math.hypot(p[1], p[2]) + Math.hypot(q[1], q[2])) / 2, G = 0.5 * (1 - Math.sqrt(Cm ** 7 / (Cm ** 7 + P7)));
    const a1 = (1 + G) * p[1], a2 = (1 + G) * q[1], C1 = Math.hypot(a1, p[2]), C2 = Math.hypot(a2, q[2]);
    const hue = (b, a) => { const h = Math.atan2(b, a) / RAD; return h < 0 ? h + 360 : h; };
    const h1 = hue(p[2], a1), h2 = hue(q[2], a2), none = C1 * C2 === 0, far = Math.abs(h1 - h2) > 180;
    let dh = none ? 0 : h2 - h1; if (Math.abs(dh) > 180) dh -= 360 * Math.sign(dh);
    const dH = 2 * Math.sqrt(C1 * C2) * Math.sin(dh / 2 * RAD), L = (p[0] + q[0]) / 2, C = (C1 + C2) / 2, hs = h1 + h2;
    const h = none ? hs : far ? (hs < 360 ? hs + 360 : hs - 360) / 2 : hs / 2;
    const T = 1 - 0.17 * Math.cos((h - 30) * RAD) + 0.24 * Math.cos(2 * h * RAD) + 0.32 * Math.cos((3 * h + 6) * RAD) - 0.2 * Math.cos((4 * h - 63) * RAD);
    const l = (q[0] - p[0]) / (1 + 0.015 * (L - 50) ** 2 / Math.sqrt(20 + (L - 50) ** 2)), c = (C2 - C1) / (1 + 0.045 * C), e = dH / (1 + 0.015 * C * T);
    const Rt = -Math.sin(60 * Math.exp(-(((h - 275) / 25) ** 2)) * RAD) * 2 * Math.sqrt(C ** 7 / (C ** 7 + P7));
    return Math.sqrt(l * l + c * c + e * e + Rt * c * e);
  }

  // ---------------------------------------------------------------- the camera in front of the stage (camera.py)
  const S80 = [183, -40, -15, -25, 180, -27, 1, -32, 159].map((v) => v / 128), S80I = inv(S80), FULL = 1.06, GREY = 0.075;
  const CAM = mul([11896, -5110, -1076, -3181, 11378, 2048, -519, 1224, 5166].map((v) => v / 10000), M709);
  const DNG = CAM.map((v, k) => v / (CAM[3 * (k / 3 | 0)] + CAM[3 * (k / 3 | 0) + 1] + CAM[3 * (k / 3 | 0) + 2]));
  // linear BT.709, middle grey 0.18 -> white-balanced RAW (1 = its white), and that -> the light in front of the stage
  const TO_RAW = DNG.map((v) => v * GREY / 0.18), TO_LIGHT = S80.map((v) => v / FULL);
  const FROM_LIGHT = inv(mul(TO_LIGHT, TO_RAW));
  const clampRaw = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
  const light = (scene, o) => { const w = apply(TO_RAW, scene, o || [0, 0, 0]); w[0] = clampRaw(w[0]); w[1] = clampRaw(w[1]); w[2] = clampRaw(w[2]); return apply(TO_LIGHT, w, w); };
  const lightOpen = (scene) => apply(TO_LIGHT, apply(TO_RAW, scene));                     // nothing clipped
  const sensor = (x) => { const w = apply(S80I, x).map((v) => clampRaw(v * FULL)); return apply(TO_LIGHT, w, w); };
  const scene = (x, o) => apply(FROM_LIGHT, x, o);

  // ---------------------------------------------------------------- the tables
  // The sectors of the camera's Colour Profile: where a fit starts
  const H0 = [12197, 8192, 3095, 28945, 24212, 16111, 9466, 6736, 30401, 27489, 20753, 15019], HW = [3823, 3959, 5006, 6872, 4642, 8055, 5461, 2685, 9057, 2867, 6690, 5643];
  const HUE64 = ['0 6 11 17 22 28 33 39 44 50 55 61 55 41 28 14', '0 12 24 37 49 61 58 52 46 41 35 29 23 17 12 6', '0 5 11 16 22 27 32 38 43 49 54 60 58 43 29 14', '0 19 37 56 60 55 50 45 40 35 30 25 20 15 10 5',
    '0 6 11 17 22 28 33 39 45 50 56 61 54 40 27 13', '0 7 14 20 27 34 41 48 55 61 56 46 37 28 19 9', '0 8 16 24 32 39 47 55 63 55 47 39 32 24 16 8', '0 7 15 22 29 36 44 51 58 60 52 43 34 26 17 9',
    '0 7 13 20 26 33 39 46 52 59 60 50 40 30 20 10', '0 8 16 23 31 39 47 54 62 56 48 40 32 24 16 8', '0 8 15 23 30 38 46 53 61 57 49 41 33 24 16 8', '0 22 44 62 57 53 48 43 38 34 29 24 19 14 10 5'].map((s) => s.split(' ').map(Number));
  const N17 = (v, wrap) => { const o = new Float64Array(17); for (let n = 0; n < 16; n++) o[n] = v[n]; o[16] = wrap ? v[0] : 0; return o; };
  const recip = (w) => { if (w <= 0) return 0; for (let e = 0; e < 16; e++) { const m = roundEven(2 ** (e + 8) / w); if (m >= 128 && m <= 255) return e << 8 | m; } return 0; };
  const roundEven = (x) => { const f = Math.floor(x), d = x - f; return d < 0.5 ? f : d > 0.5 ? f + 1 : f % 2 ? f + 1 : f; };
  const effWidth = (w) => { const r = recip(Math.round(w)); return r ? 2 ** ((r >> 8) + 8) / (r & 255) : w; };

  /** The camera's own sectors with nothing added, a straight gamma and tone: what a fit and the reader fill in.
   *  prof: [chroma, hue, luma] x [over hue, over chroma] per sector, and one over Y; add: chroma, hue, luma in the camera's units */
  function tables() {
    return { m: [1, 0, 0, 0, 1, 0, 0, 0, 1], gamma: Float64Array.from({ length: 768 }, (_, i) => (i & 255) / 255), tone: Float64Array.from({ length: 256 }, (_, i) => i / 256), cb: 1, cr: 1,
      sec: H0.map((h, s) => ({ on: true, h0: h, hw: HW[s], c0: 0, cw: effWidth(1023), y0: 0, yw: effWidth(1023), wrap: false, add: [0, 0, 0],
        ph: [0, 1, 2].map(() => N17(HUE64[s].map((v) => v / 64))), pc: [0, 1, 2].map(() => N17(HUE64[s].map((_, n) => n / 16))), py: N17(new Array(16).fill(1)) })) };
  }

  // ---------------------------------------------------------------- what the camera does after the tables, on every look
  const GY = [0, 12, 18, 24, 30, 36, 42, 50, 60, 75, 90, 120, 160, 200, 255], GC = [0, 4, 8, 12, 16, 20, 25, 30, 40, 60, 100, 140];
  const GG = ['191 337 485 632 769 888 984', '283 403 524 652 781 894 984', '372 471 570 674 791 895 982', '452 543 637 727 827 916 990', '530 618 709 791 878 960', '609 690 775 851 927 984', '683 776 860 930 976', '741 846 929 978 989', '777 872 948 988',
    '800 876 946 983 996', '828 889 946 976 1000 1000 1000 1000 1000 1000 1000 980', '863 917 965 990 1000 1000 1000 1000 1000 1000 992 965', '898 951 995 1000 1000 1000 1000 1000 1000 1000 1000 985', '930 976', '960 989 1000 992 981 976 969 958 942 938 976']
    .map((s) => { const v = s.split(' ').map((x) => x / 1000); while (v.length < 12) v.push(1); return v; });
  const CMAX = 200, SIX = -0.06056, CAP = 125 / 255;
  // The chroma gain at whole Y and C codes (its nodes are whole, so reading between these is exact), to the power p
  function gainGrid(p) {
    const at = (list, v) => { let k = 0; while (k < list.length - 2 && v >= list[k + 1]) k++; return [k, Math.min(1, (v - list[k]) / (list[k + 1] - list[k]))]; };
    const o = new Float64Array(256 * (CMAX + 1));
    for (let y = 0; y < 256; y++) for (let c = 0; c <= CMAX; c++) {
      const [i, f] = at(GY, y), [j, u] = at(GC, c), G = (a, b) => GG[a][b] ** p;
      o[y * (CMAX + 1) + c] = (G(i, j) * (1 - f) + G(i + 1, j) * f) * (1 - u) + (G(i, j + 1) * (1 - f) + G(i + 1, j + 1) * f) * u;
    }
    return o;
  }
  const GAIN = gainGrid(1), g3 = [1, 0, 0];
  function gain(grid, y8, c8) {                            // [g, dg/dY8, dg/dC8]
    const y = y8 < 0 ? 0 : y8 > 255 ? 255 : y8, c = c8 > CMAX ? CMAX : c8, i = Math.min(254, y | 0), j = Math.min(CMAX - 1, c | 0), f = y - i, u = c - j, k = i * (CMAX + 1) + j;
    const a = grid[k], b = grid[k + 1], d = grid[k + CMAX + 1], e = grid[k + CMAX + 2];
    g3[0] = (a * (1 - u) + b * u) * (1 - f) + (d * (1 - u) + e * u) * f; g3[1] = (d - a) * (1 - u) + (e - b) * u; g3[2] = (b - a) * (1 - f) + (e - d) * f; return g3;
  }
  const clip = (x) => (x < 0 ? 0 : x > 1 ? 1 : x), cap = (x) => (x < -CAP ? -CAP : x > CAP ? CAP : x);
  /** A wanted colour (R G B) as it comes out when the tables give exactly it: the grid of the gain may be a weaker one */
  function after(rgb, grid = GAIN) {
    const y = 0.299 * rgb[0] + 0.587 * rgb[1] + 0.114 * rgb[2], b = (rgb[2] - y) / 1.772, r = (rgb[0] - y) / 1.402, g = gain(grid, y * 255, Math.hypot(b, r) * 255)[0];
    return toRgb(y, cap(b * g), cap(r * g), rgb);
  }
  function toRgb(y, b, r, o) { const R = y + 1.402 * r, B = y + 1.772 * b; o[0] = clip(R); o[2] = clip(B); o[1] = clip((y - 0.299 * R - 0.114 * B) / 0.587); return o; }

  const W = [0.299, 0.587, 0.114], OFF = [[0, 1], [0, 2], [1, 0], [1, 2], [2, 0], [2, 1]];
  const mm = [0, 0, 0], gg = [0, 0, 0], sl = [0, 0, 0], D = [0, 0, 0], dD = new Float64Array(9);
  /** Light x through the tables t into o (Y, Cb, Cr: 0..1, +-0.5). stages false: the tables alone.
   *  J: the derivatives by a fit's free values (fit.js): add(value, dY, dCb, dCr) and the two arrays they go to */
  function ycc(t, x, o, stages = true, J = null) {
    const m = t.m, x0 = x[0], x1 = x[1], x2 = x[2];
    for (let c = 0; c < 3; c++) mm[c] = m[3 * c] * x0 + m[3 * c + 1] * x1 + m[3 * c + 2] * x2;
    let green = false, red = false;
    if (stages && mm[1] >= mm[0] && mm[1] >= mm[2]) {     // the green axis of the camera's six-axis step
      green = true; red = mm[0] >= mm[2]; const w = SIX * (mm[1] - (red ? mm[0] : mm[2])); mm[0] -= w; mm[2] += w;
    }
    const gamma = t.gamma;
    for (let c = 0; c < 3; c++) {
      const v = clip(mm[c]) * 255, i = v >= 254 ? 254 : v | 0, a = gamma[256 * c + i], b = gamma[256 * c + i + 1];
      gg[c] = a + (b - a) * (v - i); sl[c] = mm[c] > 0 && mm[c] < 1 ? (b - a) * 255 : 0;
      if (J) { J.node[c] = i; J.part[c] = v - i; }
    }
    let y = W[0] * gg[0] + W[1] * gg[1] + W[2] * gg[2], cb = (gg[2] - y) / 1.772 * t.cb, cr = (gg[0] - y) / 1.402 * t.cr;
    if (J) J.front(x, green, red, sl, y, gg);
    const ty = clip(y) * 256, j = ty >= 254 ? 254 : ty | 0, ta = t.tone[j], tb = t.tone[j + 1], slope = y > 0 && y < 1 ? (tb - ta) * 256 : 0;
    y = clip(ta + (tb - ta) * (ty - j));
    if (J) J.tone(slope, j, ty - j);
    const y10 = y * 1023, b10 = cb * 1024, r10 = cr * 1024, c = Math.sqrt(b10 * b10 + r10 * r10);
    let h = Math.atan2(r10, b10) * TURN / (2 * Math.PI); if (h < 0) h += TURN;
    D[0] = D[1] = D[2] = 0; dD.fill(0);
    for (let bank = 0; bank < 12; bank += 6) for (let s = bank; s < bank + 6; s++) {
      const q = t.sec[s]; if (!q.on) continue;
      let at = h - q.h0; if (at < 0) at += TURN;
      const ih = at * 16 / q.hw, ic = (c - q.c0) * 16 / q.cw; if (ih >= 16 || ic < 0 || ic >= 16) continue;
      const a0 = q.add[0], a1 = q.add[1], a2 = q.add[2]; if (!J && !a0 && !a1 && !a2) break;
      let wy = 1, dwy = 0;
      if (q.yw > 0) { const iy = (y10 - q.y0) * 16 / q.yw; if (iy < 0 || iy >= 16) break; const k = iy | 0; dwy = q.py[k + 1] - q.py[k]; wy = q.py[k] + dwy * (iy - k); dwy *= 16 / q.yw; }
      const hi = ih | 0, hf = ih - hi, ci = ic | 0, cf = ic - ci;
      for (let op = 0; op < 3; op++) {
        const A = q.add[op], ph = q.ph[op], pc = q.pc[op], dh = ph[hi + 1] - ph[hi], wh = ph[hi] + dh * hf, dc = pc[ci + 1] - pc[ci], wc = pc[ci] + dc * cf;
        D[op] += A * wh * wc * wy;
        if (J) {
          dD[3 * op] += A * dh * 16 / q.hw * wc * wy; dD[3 * op + 1] += A * wh * dc * 16 / q.cw * wy; dD[3 * op + 2] += A * wh * wc * dwy;
          J.sector(s, op, wh * wc * wy, A * wh * wy, ci, cf, -A * wc * wy * dh * 16 / q.hw, ih);
        }
      }
      break;                                               // one sector of a bank acts
    }
    const c2 = Math.max(0, c + D[0]), y3 = y10 + D[2], th = D[1] * 2 * Math.PI / TURN, ct = Math.cos(th), st = Math.sin(th), big = c > 1e-9, s_ = big ? c2 / c : Math.max(0, 1 + dD[1]);
    if (J) J.out(big, c, c2, b10, r10, D, dD, ct, st, s_, y3 > 0 && y3 < 1023);
    y = clip(y3 / 1023); cb = s_ * (ct * b10 - st * r10) / 1024; cr = s_ * (st * b10 + ct * r10) / 1024;
    if (stages) {
      const C = Math.hypot(cb, cr), [g, gy, gc] = gain(GAIN, y * 255, C * 255);
      if (J) J.after(y > 0 && y < 1, cb, cr, C, g, gy * 255, gc * 255, CAP);
      cb = cap(cb * g); cr = cap(cr * g);
    }
    o[0] = y; o[1] = cb; o[2] = cr; return o;
  }
  const rgb = (t, x, o = [0, 0, 0], stages = true) => { ycc(t, x, o, stages); return toRgb(o[0], o[1], o[2], o); };

  // ---------------------------------------------------------------- the block (docs/formats/isp.md section 5)
  // the camera multiplies its own matrix by the look's, in whole steps
  const words = (b, at, n, signed) => { const v = new DataView(b.buffer, b.byteOffset, b.byteLength); return Array.from({ length: n }, (_, k) => (signed ? v.getInt16(at + 2 * k, true) : v.getUint16(at + 2 * k, true))); };
  const readMatrix = (b) => mul(compose(words(b, 8, 9, true)).map((x) => x / 128), S80I);
  const readTone = (b) => ({ gamma: Float64Array.from(words(b, 32, 768), (x) => x / 4095), tone: Float64Array.from(words(b, 1568, 256), (x) => x / 1023) });
  const WEIGHTS = new Map();                               // rows of weights seen before: most sectors share theirs
  function readSectors(b) {
    const mask = words(b, 2080, 1)[0];
    return Array.from({ length: 12 }, (_, s) => {
      const [h0, hw, c0, cw, y0, yw] = words(b, 2088 + 24 * s, 6), [hue, chroma, luma] = words(b, 2106 + 24 * s, 3, true), wrap = hw >= TURN - 1;
      const row = (k, around) => { const raw = words(b, 2376 + 224 * s + 32 * k, 16, true), key = `${around}${raw}`; if (!WEIGHTS.has(key)) { if (WEIGHTS.size > 4000) WEIGHTS.clear(); WEIGHTS.set(key, N17(raw.map((x) => Math.max(-64, Math.min(63, Math.floor((x + 128) / 256))) / 64), around)); } return WEIGHTS.get(key); };
      return { on: !!(mask >> s & 1), h0, hw: effWidth(hw), c0, cw: effWidth(cw), y0, yw: yw ? effWidth(yw) : 0, wrap, add: [chroma, hue, luma], ph: [0, 2, 4].map((k) => row(k, wrap)), pc: [1, 3, 5].map((k) => row(k, false)), py: row(6, false) };
    });
  }
  /** From a block: the tables as the camera holds them */
  function readBlock(b) {
    const v = new DataView(b.buffer, b.byteOffset, b.byteLength), u = (at) => v.getUint16(at, true), i = (at) => v.getInt16(at, true);
    if (b.length !== BLOCK || u(0) !== 1) throw new Error('This file is for another camera or a newer OMKit.');
    const has = u(2), t = tables();
    if (has & 1) t.m = readMatrix(b);
    if (has & 8) { t.cb = u(28) / 144; t.cr = u(30) / 182; }
    const own = readTone(b); if (has & 2) t.gamma = own.gamma; if (has & 4) t.tone = own.tone;
    if (has & 16) t.sec = readSectors(b);
    return t;
  }
  const q7 = (v) => (v >= 0 ? (v + 64) >> 7 : -((-v + 64) >> 7));
  function compose(f) {                                    // the look's matrix times the camera's, Q7, its rows brought back to 128
    const base = S80.map((v) => Math.round(v * 128)), o = mul(f, base).map(q7);
    for (let r = 0; r < 3; r++) o[4 * r] += 128 - o[3 * r] - o[3 * r + 1] - o[3 * r + 2];
    return o;
  }
  /** To a block. raw: { m: Q7 x 9, gamma 768 of 0..4095, tone 256 of 0..1023, cb, cr, sec: [{ h0, hw, add, ph, pc, py, and cw, yw where they are not 1023 }] }, weights as n / 64 */
  function writeBlock(raw) {
    const b = new Uint8Array(BLOCK), v = new DataView(b.buffer), u = (at, x) => v.setUint16(at, x, true), i = (at, x) => v.setInt16(at, x, true);
    u(0, 1); u(2, 31); u(4, 2);                            // all five parts, over Natural
    raw.m.forEach((x, k) => i(8 + 2 * k, x)); u(28, raw.cb); u(30, raw.cr);
    raw.gamma.forEach((x, k) => u(32 + 2 * k, x)); raw.tone.forEach((x, k) => u(1568 + 2 * k, x)); u(2080, 4095);
    raw.sec.forEach((q, s) => {
      const at = 2088 + 24 * s;
      [q.h0, q.hw, 0, q.cw || 1023, 0, q.yw ?? 1023, recip(q.hw), recip(q.cw || 1023), recip(q.yw ?? 1023)].forEach((x, k) => u(at + 2 * k, x));
      i(at + 18, q.add[1]); i(at + 20, q.add[0]); i(at + 22, q.add[2]);
      [q.ph[0], q.pc[0], q.ph[1], q.pc[1], q.ph[2], q.pc[2], q.py].forEach((p, k) => p.forEach((x, n) => i(2376 + 224 * s + 32 * k + 2 * n, x * 256)));
    });
    return b;
  }

  // ---------------------------------------------------------------- the file (docs/formats/isp.md)
  const CRC = Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? n >>> 1 ^ 0xedb88320 : n >>> 1; return n >>> 0; });
  const crc32 = (b) => { let c = 0xffffffff; for (const x of b) c = CRC[(c ^ x) & 255] ^ c >>> 8; return (c ^ 0xffffffff) >>> 0; };
  const ascii = (s) => Uint8Array.from(s, (c) => c.charCodeAt(0));
  function writeFile(name, block, meta = {}) {
    const parts = [['ISPB', block], ['META', ascii(Object.entries(meta).map(([k, v]) => `${k}=${v}\n`).join(''))]], head = 64 + 16 * parts.length, pad = (n) => n + 15 & ~15;
    const b = new Uint8Array(head + parts.reduce((n, p) => n + pad(p[1].length), 0)), v = new DataView(b.buffer);
    b.set(ascii('OISP')); v.setUint16(4, 1, true); b.set(ascii('OM5M2'), 8); v.setUint16(16, parts.length, true); v.setUint32(20, b.length, true); v.setUint32(24, 64, true); b.set(ascii(name.slice(0, 31)), 32);
    let at = head;
    parts.forEach(([tag, data], k) => { const e = 64 + 16 * k; b.set(ascii(tag), e); v.setUint32(e + 4, at, true); v.setUint32(e + 8, data.length, true); v.setUint32(e + 12, crc32(data), true); b.set(data, at); at += pad(data.length); });
    v.setUint32(28, crc32(b.subarray(0, head)), true); return b;
  }
  function readFile(buf) {                                 // { name, block }
    const b = new Uint8Array(buf), v = new DataView(b.buffer, b.byteOffset, b.byteLength), bad = (why) => { throw new Error(`This .ISP file ${why}.`); }, text = (a, n) => String.fromCharCode(...b.subarray(a, a + n)).split('\0')[0];
    if (b.length < 64 || text(0, 4) !== 'OISP') bad('is not a film file of OMKit');
    if (v.getUint16(4, true) !== 1 || text(8, 8) !== 'OM5M2') bad('is for another camera or a newer OMKit');
    const n = v.getUint16(16, true), dir = v.getUint32(24, true), head = new Uint8Array(64 + 16 * n);
    if (v.getUint32(20, true) !== b.length || n > 16 || dir + 16 * n > b.length) bad('is damaged');
    head.set(b.subarray(0, 64)); head.fill(0, 28, 32); head.set(b.subarray(dir, dir + 16 * n), 64); if (crc32(head) !== v.getUint32(28, true)) bad('is damaged');
    for (let k = 0; k < n; k++) {
      const e = dir + 16 * k, at = v.getUint32(e + 4, true), size = v.getUint32(e + 8, true); if (text(e, 4) !== 'ISPB') continue;
      const block = b.slice(at, at + size); if (crc32(block) !== v.getUint32(e + 12, true)) bad('is damaged');
      return { name: text(32, 32), block };
    }
    return bad('holds no colour tables');
  }

  return { M709, mul, inv, apply, encode, decode, lab, de2000, light, lightOpen, sensor, scene, S80I, FULL, GREY, TURN, tables, N17, H0, HW, HUE64, effWidth, roundEven, compose, readMatrix, readTone, readSectors, gainGrid, after, ycc, rgb, toRgb, W, OFF, SIX, readBlock, writeBlock, writeFile, readFile, crc32 };
})();
if (typeof module !== 'undefined') module.exports = ISP;
