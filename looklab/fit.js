// Fits the OM-5's colour tables (isp.js) to any look: a function from the light in front of the colour stage to R G B.
// OMKit's ISP fitter (apps/ispkit fit.py, train.py; necrostaz/omkit, Apache-2.0, Copyright 2026 The OMKit Authors) in the
// browser, changed: its "Best" recipe and its black and white one only, the colour prior of 16^3 cells, and the normal
// equations put together from each colour's few derivatives that are not 0, which makes it quick enough without a graphics card.
'use strict';
const Fit = (() => {
  const M = typeof module !== 'undefined' ? require('./isp.js') : ISP, CELLS = typeof module !== 'undefined' ? require('./prior.js') : PRIOR;
  const { TURN, W } = M, KG = 33, KT = 17, TOP = 63 / 64;

  // ---------------------------------------------------------------- the colours it is fitted on
  const CHART = [115, 82, 68, 194, 150, 130, 98, 122, 157, 87, 108, 67, 133, 128, 177, 103, 189, 170, 214, 126, 44, 80, 91, 166, 193, 90, 99, 94, 60, 108, 157, 188, 64, 224, 163, 46,
    56, 61, 150, 70, 148, 73, 175, 54, 60, 231, 199, 31, 187, 86, 149, 8, 133, 161, 243, 243, 242, 200, 200, 200, 160, 160, 160, 122, 122, 121, 85, 85, 85, 52, 52, 52];
  const chart = () => Array.from({ length: 24 }, (_, k) => CHART.slice(3 * k, 3 * k + 3).map((v) => M.decode(v / 255)));
  const M709I = M.inv(M.M709), WHITE = [0.95047, 1, 1.08883];
  function ofLab(L, C, hue) {                              // linear BT.709
    const fy = (L + 16) / 116, a = C * Math.cos(hue * Math.PI / 180), b = C * Math.sin(hue * Math.PI / 180), back = (f) => (f ** 3 > 216 / 24389 ? f ** 3 : (116 * f - 16) * 27 / 24389);
    return M.apply(M709I, [back(fy + a / 500) * WHITE[0], L > 8 ? fy ** 3 : L * 27 / 24389, back(fy - b / 200) * WHITE[2]]);
  }
  const inside = (c) => Math.min(...c) >= 0 && Math.max(...c) <= 1;
  function colours() {                                     // { x: light, w }
    const x = [], w = [], put = (c, weight) => { x.push(c); w.push(weight); };
    const scenes = (list, weight) => list.map(M.lightOpen).filter(inside).forEach((c) => put(c, weight));
    const patches = (Ls, Cs, hs) => Ls.flatMap((L) => Cs.flatMap((C) => hs.map((h) => ofLab(L, C, h)))).filter(inside);
    for (let r = 0; r < 9; r++) for (let g = 0; g < 9; g++) for (let b = 0; b < 9; b++) {
      const e = [r / 8, g / 8, b / 8], l = M.lab(e); put(e.map(M.decode), 3 / (1 + (l[1] ** 2 + l[2] ** 2) / 35 ** 2));
    }
    for (let k = -4; k < 4; k++) scenes(chart().map((c) => c.map((v) => v * 2 ** k)), 4);
    for (let k = 0; k < 64; k++) { const v = k ? 2 ** (-12 * (63 - k) / 62) : 0; put([v, v, v], 200); }
    const raw = Uint8Array.from(atob(CELLS), (c) => c.charCodeAt(0)); let sum = 0;
    for (let k = 3; k < raw.length; k += 4) sum += raw[k] ** 2;
    for (let k = 0; k < raw.length; k += 4) put(M.light([0, 1, 2].map((c) => M.decode(raw[k + c] / 255))), 1000 * raw[k + 3] ** 2 / sum);
    scenes(patches([30, 40, 50, 60, 70, 80], [12, 20, 28], [30, 40, 50, 60]), 10);                                              // skin
    scenes(patches([20, 35, 50, 65, 80, 92], [2, 4, 6], [0, 45, 90, 135, 180, 225, 270, 315]), 4);                              // near grey
    scenes(patches([25, 35, 45, 55, 65], [10, 18, 26, 34], [95, 105, 115, 125, 135]), 4);                                       // leaves and grass
    return { x, w };
  }

  // ---------------------------------------------------------------- the values: one list, a fit moves some of them
  const AT = { gamma: 0, tone: 99, off: 116, k: 122, add: 123, pc: 159, h0: 735, hw: 747, n: 759 }, UNIT = [1023, TURN / 360, 1023], HMOST = [0.5, 100, 0.125];
  const KNOT = Array.from({ length: KG }, (_, k) => (k ? 255 ** ((k - 1) / (KG - 2) - 1) : 0)); KNOT[KG - 1] = 1;
  const between = (knots, v) => { let k = 0; while (k < knots.length - 2 && v >= knots[k + 1]) k++; return [k, (v - knots[k]) / (knots[k + 1] - knots[k])]; };
  const GN = Array.from({ length: 256 }, (_, i) => between(KNOT, i / 255)), TN = Array.from({ length: 256 }, (_, i) => [i >> 4, (i & 15) / 16]);

  function start(look) {
    const v = new Float64Array(AT.n);
    KNOT.forEach((t, k) => look([t, t, t]).forEach((y, c) => { v[c * KG + k] = y; }));
    for (let k = 0; k < KT; k++) v[AT.tone + k] = k / (KT - 1);
    v[AT.k] = 1;
    for (let i = 0; i < 576; i++) v[AT.pc + i] = (i & 15) / 16;
    M.H0.forEach((h, s) => { v[AT.h0 + s] = h * 360 / TURN; v[AT.hw + s] = M.HW[s] * 360 / TURN; });
    return v;
  }
  const diagonal = (o) => [1 - o[0] - o[1], o[0], o[1], o[2], 1 - o[2] - o[3], o[3], o[4], o[5], 1 - o[4] - o[5]];
  const limit = (x) => (x < 0 ? 0 : x > 1 ? 1 : x);
  // The values into the tables t. cfg.fixed: all but the curves and the strength are as the camera holds them already
  function fill(t, v, cfg) {
    for (let i = 0; i < 256; i++) {
      const [k, f] = GN[i], [j, u] = TN[i];
      for (let c = 0; c < 3; c++) t.gamma[256 * c + i] = limit(v[c * KG + k] * (1 - f) + v[c * KG + k + 1] * f);
      t.tone[i] = limit(v[AT.tone + j] * (1 - u) + v[AT.tone + j + 1] * u);
    }
    t.cb = t.cr = v[AT.k]; if (cfg.fixed) return t;
    t.m = diagonal(v.subarray(AT.off, AT.off + 6));
    t.sec.forEach((q, s) => {
      q.h0 = v[AT.h0 + s] * TURN / 360; q.hw = v[AT.hw + s] * TURN / 360; if (!cfg.windows) q.hw = M.effWidth(q.hw);
      for (let op = 0; op < 3; op++) { q.add[op] = v[AT.add + 12 * op + s] * UNIT[op]; for (let n = 0; n < 16; n++) q.pc[op][n] = v[AT.pc + 192 * op + 16 * s + n]; }
    });
    return t;
  }
  function layout(cfg) {                                   // each value's column, -1: held
    const col = new Int32Array(AT.n).fill(-1); let n = 0;
    for (let i = 0; i < AT.off; i++) col[i] = n++;
    if (cfg.matrix) for (let i = 0; i < 6; i++) col[AT.off + i] = n++;
    if (cfg.k) col[AT.k] = n++;
    if (cfg.sectors) for (let i = 0; i < 36; i++) col[AT.add + i] = n++;
    if (cfg.fade === 'one') { for (let op = 0; op < 3; op++) { for (let s = 0; s < 12; s++) for (let i = 1; i < 16; i++) col[AT.pc + 192 * op + 16 * s + i] = n + i - 1; n += 15; } }
    if (cfg.fade === 'each') for (let i = 0; i < 576; i++) if (i & 15) col[AT.pc + i] = n++;
    if (cfg.windows) for (let i = AT.h0; i < AT.n; i++) col[i] = n++;
    return { col, n };
  }

  // ---------------------------------------------------------------- one colour's derivatives, for ISP.ycc
  function chain(col, n, cfg) {
    const slot = new Int32Array(n).fill(-1), SIZE = 128, dy = new Float64Array(SIZE), db = new Float64Array(SIZE), dr = new Float64Array(SIZE), own = new Float64Array(3 * SIZE), cols = new Int32Array(SIZE);
    const J = { node: [0, 0, 0], part: [0, 0, 0], n: 0, cols, dy, db, dr, t: null, reset() { for (let i = 0; i < J.n; i++) slot[cols[i]] = -1; J.n = 0; } };
    const at = (value) => { const c = col[value]; if (c < 0) return -1; let s = slot[c]; if (s < 0) { s = slot[c] = J.n++; cols[s] = c; dy[s] = db[s] = dr[s] = 0; own[3 * s] = own[3 * s + 1] = own[3 * s + 2] = 0; } return s; };
    const channel = (c, value, d) => { const s = at(value); if (s < 0 || !d) return; const k = J.t.cb; dy[s] += W[c] * d; db[s] += ((c === 2) - W[c]) / 1.772 * k * d; dr[s] += ((c === 0) - W[c]) / 1.402 * k * d; };
    J.front = (x, green, red, sl, y, g) => {
      for (let c = 0; c < 3; c++) for (let e = 0; e < 2; e++) {
        const i = J.node[c] + e, p = e ? J.part[c] : 1 - J.part[c], [k, f] = GN[i], raw = J.v[c * KG + k] * (1 - f) + J.v[c * KG + k + 1] * f;
        if (raw < 0 || raw > 1) continue;
        if (f < 1) channel(c, c * KG + k, p * (1 - f)); if (f) channel(c, c * KG + k + 1, p * f);
      }
      if (cfg.matrix) M.OFF.forEach(([r, c], q) => {
        const d = x[c] - x[r]; channel(r, AT.off + q, sl[r] * d);
        if (green && (r === 1 || r === (red ? 0 : 2))) { const w = M.SIX * (r === 1 ? d : -d); channel(0, AT.off + q, -sl[0] * w); channel(2, AT.off + q, sl[2] * w); }
      });
      if (cfg.k) { const s = at(AT.k); db[s] += (g[2] - y) / 1.772; dr[s] += (g[0] - y) / 1.402; }
    };
    J.tone = (slope, j, u) => {
      for (let i = 0; i < J.n; i++) dy[i] *= slope;
      for (let e = 0; e < 2; e++) {
        const [k, f] = TN[j + e], p = e ? u : 1 - u, raw = J.v[AT.tone + k] * (1 - f) + J.v[AT.tone + k + 1] * f; if (raw < 0 || raw > 1) continue;
        dy[at(AT.tone + k)] += p * (1 - f); if (f) dy[at(AT.tone + k + 1)] += p * f;
      }
    };
    J.sector = (s, op, w, rest, ci, cf, dh, ih) => {
      if (cfg.fixed || !cfg.sectors) return;
      let i = at(AT.add + 12 * op + s); own[3 * i + op] += UNIT[op] * w;
      if (cfg.fade) { const a = AT.pc + 192 * op + 16 * s + ci; if (ci) { i = at(a); own[3 * i + op] += rest * (1 - cf); } if (ci < 15) { i = at(a + 1); own[3 * i + op] += rest * cf; } }
      if (cfg.windows) { i = at(AT.h0 + s); own[3 * i + op] += dh * TURN / 360; i = at(AT.hw + s); own[3 * i + op] += dh * ih / 16 * TURN / 360; }
    };
    J.out = (big, c, c2, b, r, D, dD, ct, st, s_, clear) => {
      const ub = big ? b / c : 0, ur = big ? r / c : 0, per = TURN / (2 * Math.PI) / (big ? c : 1), Rb = ct * b - st * r, Rr = st * b + ct * r;
      for (let i = 0; i < J.n; i++) {
        const y = dy[i] * 1023, p = db[i] * 1024, q = dr[i] * 1024, dc = ub * p + ur * q, dh = (-ur * p + ub * q) * per;
        const a = dD[0] * dh + dD[1] * dc + dD[2] * y + own[3 * i], h = dD[3] * dh + dD[4] * dc + dD[5] * y + own[3 * i + 1], l = dD[6] * dh + dD[7] * dc + dD[8] * y + own[3 * i + 2];
        const ds = big && c2 > 0 ? (a - D[0] / c * dc) / c : 0, t = h * 2 * Math.PI / TURN;
        dy[i] = clear ? (y + l) / 1023 : 0; db[i] = (s_ * (ct * p - st * q) + Rb * ds - s_ * Rr * t) / 1024; dr[i] = (s_ * (st * p + ct * q) + Rr * ds + s_ * Rb * t) / 1024;
      }
    };
    J.after = (clear, b, r, C, g, gy, gc, most) => {
      const ub = C > 1e-9 ? b / C : 0, ur = C > 1e-9 ? r / C : 0, sb = Math.abs(b * g) < most ? 1 : 0, sr = Math.abs(r * g) < most ? 1 : 0;
      for (let i = 0; i < J.n; i++) { const d = (clear ? gy * dy[i] : 0) + gc * (ub * db[i] + ur * dr[i]); db[i] = sb * (g * db[i] + b * d); dr[i] = sr * (g * dr[i] + r * d); }
    };
    return J;
  }

  // ---------------------------------------------------------------- the distance: CIEDE2000, straightened at the wanted colour
  function metric(l) {
    const [L, a, b] = l, P7 = 25 ** 7, C = Math.hypot(a, b), G = 0.5 * (1 - Math.sqrt(C ** 7 / (C ** 7 + P7))), ap = (1 + G) * a, Cp = Math.hypot(ap, b), r = Math.PI / 180, h = (Math.atan2(b, ap) / r + 360) % 360;
    const T = 1 - 0.17 * Math.cos((h - 30) * r) + 0.24 * Math.cos(2 * h * r) + 0.32 * Math.cos((3 * h + 6) * r) - 0.2 * Math.cos((4 * h - 63) * r), Rt = -Math.sin(60 * Math.exp(-(((h - 275) / 25) ** 2)) * r) * 2 * Math.sqrt(Cp ** 7 / (Cp ** 7 + P7));
    const ur = Cp > 1e-6 ? [ap / Cp, b / Cp] : [1, 0], Sc = 1 + 0.045 * Cp, Sh = 1 + 0.015 * Cp * T, dC = [ur[0] * (1 + G) / Sc, ur[1] / Sc], dH = [-ur[1] * (1 + G) / Sh, ur[0] / Sh], q = Math.sqrt(Math.max(1 - Rt * Rt / 4, 1e-6));
    return [(Math.sqrt(20 + (L - 50) ** 2)) / (Math.sqrt(20 + (L - 50) ** 2) + 0.015 * (L - 50) ** 2), dC[0] + Rt / 2 * dH[0], dC[1] + Rt / 2 * dH[1], dH[0] * q, dH[1] * q];
  }
  const E = 216 / 24389, KK = 24389 / 27, slopeLin = (v) => (v <= 0.04045 ? 1 / 12.92 : 2.4 / 1.055 * Math.pow((v + 0.055) / 1.055, 1.4)), slopeF = (t) => (t > E ? 1 / 3 * Math.cbrt(t) ** -2 : KK / 116);

  // ---------------------------------------------------------------- what keeps the curves and sectors sensible
  function rules(cfg, v, row) {                            // row(residual, value, coefficient, ...) for every rule in force
    const T = AT.tone;
    for (let c = 0; c < 3; c++) {
      const g = c * KG;
      for (let k = 0; k + 2 < KG; k++) row(0.6 * (v[g + k] - 2 * v[g + k + 1] + v[g + k + 2]), g + k, 0.6, g + k + 1, -1.2, g + k + 2, 0.6);
      for (let k = 0; k + 1 < KG; k++) { const d = v[g + k + 1] - v[g + k]; if (d < 0) row(300 * d, g + k, -300, g + k + 1, 300); }
      if (cfg.mono === 'neutral' && c) for (let k = 0; k < KG; k++) row(300 * (v[g + k] - v[k]), g + k, 300, k, -300);
    }
    for (let k = 0; k + 2 < KT; k++) row(2 * (v[T + k] - 2 * v[T + k + 1] + v[T + k + 2]), T + k, 2, T + k + 1, -4, T + k + 2, 2);
    for (let k = 0; k + 1 < KT; k++) {
      const d = v[T + k + 1] - v[T + k]; if (d < 0) row(300 * d, T + k, -300, T + k + 1, 300);
      if (d * 16 > 2) row(20 * (d * 16 - 2), T + k, -320, T + k + 1, 320);
    }
    for (let k = 0; k < (cfg.mono ? KT : 4); k++) { const f = cfg.mono ? 304 : 50; row(f * (v[T + k] - k / 16), T + k, f); }
    if (cfg.mono && cfg.matrix) {                          // every row the same weights of R, G and B
      const m = diagonal(v.subarray(AT.off, AT.off + 6)), dm = Array.from({ length: 9 }, () => []);
      M.OFF.forEach(([r, c], q) => { dm[3 * r + c].push([AT.off + q, 1]); dm[4 * r].push([AT.off + q, -1]); });
      for (let r = 1; r < 3; r++) for (let c = 0; c < 3; c++) row(300 * (m[3 * r + c] - m[c]), ...dm[3 * r + c].flatMap(([i, f]) => [i, 300 * f]), ...dm[c].flatMap(([i, f]) => [i, -300 * f]));
    }
    if (cfg.k && v[AT.k] > 1.5) row(100 * (v[AT.k] - 1.5), AT.k, 100);
    if (cfg.sectors && !cfg.fixed) for (let i = 0; i < 36; i++) { const f = i >= 12 && i < 24 ? 0.03 : 0.5; row(f * v[AT.add + i], AT.add + i, f); }
    if (cfg.fade) for (let op = 0; op < 3; op++) for (let s = 0; s < (cfg.fade === 'one' ? 1 : 12); s++) {
      const p = AT.pc + 192 * op + 16 * s;
      for (let k = 0; k < 14; k++) row(5 * (v[p + k] - 2 * v[p + k + 1] + v[p + k + 2]), p + k, 5, p + k + 1, -10, p + k + 2, 5);
      for (let k = 1; k < 16; k++) { const e = Math.abs(v[p + k]) - TOP; if (e > 0) row(100 * e, p + k, 100 * Math.sign(v[p + k])); }
    }
  }
  function bounds(v) {                                     // within what the camera can hold
    const hold = (i, lo, hi) => { v[i] = Math.max(lo, Math.min(hi, v[i])); };
    hold(AT.k, 0, 9);
    for (let i = 0; i < 576; i++) hold(AT.pc + i, -1, TOP);
    for (let i = 0; i < 36; i++) hold(AT.add + i, -HMOST[i / 12 | 0], HMOST[i / 12 | 0]);
    for (let s = 0; s < 12; s++) { v[AT.h0 + s] = (v[AT.h0 + s] % 360 + 360) % 360; hold(AT.hw + s, 5, 359); }
  }

  // H x = -g for a symmetric H (its lower half), damped; false when it cannot be solved
  function solve(H, g, n, damp, L, x) {
    for (let i = 0; i < n; i++) {
      const ri = i * n;
      for (let j = 0; j <= i; j++) {
        const rj = j * n; let s = H[ri + j]; if (i === j) s += damp * (s + 1e-6);
        for (let k = 0; k < j; k++) s -= L[ri + k] * L[rj + k];
        if (i === j) { if (!(s > 0)) return false; L[ri + i] = Math.sqrt(s); } else L[ri + j] = s / L[rj + j];
      }
    }
    for (let i = 0; i < n; i++) { let s = -g[i]; for (let k = 0; k < i; k++) s -= L[i * n + k] * x[k]; x[i] = s / L[i * n + i]; }
    for (let i = n - 1; i >= 0; i--) { let s = x[i]; for (let k = i + 1; k < n; k++) s -= L[k * n + i] * x[k]; x[i] = s / L[i * n + i]; }
    return true;
  }

  /** Levenberg-Marquardt: the values v moved where cfg allows, so that the tables give the wanted colours */
  function run(set, v, cfg, t, tick, most = 40) {
    const { col, n } = layout(cfg), J = chain(col, n, cfg), H = new Float64Array(n * n), L = new Float64Array(n * n), g = new Float64Array(n), x = new Float64Array(n), o = [0, 0, 0], l = [0, 0, 0], rows = new Float64Array(9);
    const cost = (w, wants) => {
      let sum = 0; fill(t, w, cfg); J.t = t; J.v = w; if (wants) { H.fill(0); g.fill(0); }
      for (let i = 0; i < set.x.length; i++) {
        M.ycc(t, set.x[i], o, set.stages, wants ? J : null);
        const R = o[0] + 1.402 * o[2], B = o[0] + 1.772 * o[1], G = (o[0] - 0.299 * R - 0.114 * B) / 0.587, want = set.lab[i], q = set.metric[i], sw = set.sw[i];
        M.toRgb(o[0], o[1], o[2], o); M.lab(o, l);
        const a = l[1] - want[1], b = l[2] - want[2], e0 = sw * q[0] * (l[0] - want[0]), e1 = sw * (q[1] * a + q[2] * b), e2 = sw * (q[3] * a + q[4] * b);
        sum += e0 * e0 + e1 * e1 + e2 * e2; if (!wants) continue;
        // d residual / d (R, G, B), then / d (Y, Cb, Cr)
        const lr = R > 0 && R < 1 ? slopeLin(o[0]) : 0, lg = G > 0 && G < 1 ? slopeLin(o[1]) : 0, lb = B > 0 && B < 1 ? slopeLin(o[2]) : 0, m = M.M709, r0 = M.decode(o[0]), g0 = M.decode(o[1]), b0 = M.decode(o[2]);
        const fx = slopeF((m[0] * r0 + m[1] * g0 + m[2] * b0) / WHITE[0]) / WHITE[0], fy = slopeF(m[3] * r0 + m[4] * g0 + m[5] * b0), fz = slopeF((m[6] * r0 + m[7] * g0 + m[8] * b0) / WHITE[2]) / WHITE[2];
        for (let c = 0; c < 3; c++) {
          const s = c === 0 ? lr : c === 1 ? lg : lb, X = m[c] * fx * s, Y = m[3 + c] * fy * s, Z = m[6 + c] * fz * s, A = 500 * (X - Y), Q = 200 * (Y - Z);
          rows[c] = sw * q[0] * 116 * Y; rows[3 + c] = sw * (q[1] * A + q[2] * Q); rows[6 + c] = sw * (q[3] * A + q[4] * Q);
        }
        const N = J.n, { cols, dy, db, dr } = J;
        for (let r = 0; r < 3; r++) {
          const p = rows[3 * r], k = rows[3 * r + 1], z = rows[3 * r + 2], yy = p + k + z, bb = 1.772 * z - 0.114 * 1.772 / 0.587 * k, cc = 1.402 * p - 0.299 * 1.402 / 0.587 * k, e = r === 0 ? e0 : r === 1 ? e1 : e2;
          const d = J['r' + r] || (J['r' + r] = new Float64Array(128));
          for (let a1 = 0; a1 < N; a1++) { d[a1] = yy * dy[a1] + bb * db[a1] + cc * dr[a1]; g[cols[a1]] += d[a1] * e; }
        }
        const { r0: d0, r1: d1, r2: d2 } = J;
        for (let a1 = 0; a1 < N; a1++) { const c1 = cols[a1], at = c1 * n, p = d0[a1], k = d1[a1], z = d2[a1]; for (let b1 = 0; b1 < N; b1++) if (cols[b1] <= c1) H[at + cols[b1]] += p * d0[b1] + k * d1[b1] + z * d2[b1]; }
        J.reset();
      }
      rules(cfg, w, (r, ...at) => {
        sum += r * r; if (!wants) return;
        for (let i = 0; i < at.length; i += 2) { const c = col[at[i]]; if (c < 0) continue; g[c] += at[i + 1] * r; for (let j = 0; j < at.length; j += 2) { const d = col[at[j]]; if (d >= 0 && d <= c) H[c * n + d] += at[i + 1] * at[j + 1]; } }
      });
      return sum;
    };
    let now = cost(v, true), damp = 1e-2;
    for (let it = 0; it < most; it++) {
      let gained = 0;
      for (let k = 0; k < 8; k++, damp *= 4) {
        if (!solve(H, g, n, damp, L, x)) continue;
        const w = v.slice(); for (let i = 0; i < AT.n; i++) if (col[i] >= 0) w[i] += x[col[i]];
        bounds(w); const c = cost(w, false);
        if (c < now) { gained = (now - c) / now; now = c; v = w; damp = Math.max(damp / 3, 1e-7); break; }
      }
      if (tick) tick(it / most, now);
      if (gained < 1e-4) break;
      cost(v, true);
    }
    return { v, cost: now };
  }

  // Black and white: a* and b* of the wanted colours depend on the brightness alone
  function monoKind(labs) {
    const n = new Float64Array(51), a = new Float64Array(51), b = new Float64Array(51), bin = (l) => Math.max(0, Math.min(50, l[0] / 2 | 0)), most = (list) => list.sort((p, q) => p - q)[Math.floor(0.99 * (list.length - 1))];
    for (const l of labs) { const k = bin(l); n[k]++; a[k] += l[1]; b[k] += l[2]; }
    if (most(labs.map((l) => { const k = bin(l); return Math.hypot(l[1] - a[k] / n[k], l[2] - b[k] / n[k]); })) >= 1) return '';
    return most(labs.map((l) => Math.hypot(l[1], l[2]))) < 0.25 ? 'neutral' : 'toned';
  }

  /** The tables for a look (light -> R G B 0..1, encoded as sRGB): { block, mono }. tick(0..1) as it goes */
  function fit(look, tick = () => {}) {
    const { x, w } = colours(), plain = x.map((c) => look(c)), mono = monoKind(plain.map((c) => M.lab(c))), weak = M.gainGrid(0.35);
    // The camera thins out weak colours in the shadows on every look; the tables make up for two thirds of it, as OMKit's fitter
    const set = { x, sw: w.map(Math.sqrt), stages: true }; set.lab = plain.map((c) => M.lab(M.after([...c], weak))); set.metric = set.lab.map(metric);
    const first = start(look), steps = mono ? [{ matrix: true, mono }] : [{ matrix: true, k: true }, { matrix: true, k: true, sectors: true, fade: 'one' }, { matrix: true, k: true, sectors: true, fade: 'each', windows: true }];
    const share = mono ? [0.7] : [0.06, 0.2, 0.9]; let done = 0, tied = mono, got = { v: first };
    if (mono) { first.set([0.587, 0.114, 0.299, 0.114, 0.299, 0.587], AT.off); first[AT.k] = mono === 'neutral' ? 0 : 1; }
    steps.forEach((cfg, k) => { got = run(set, got.v, cfg, M.tables(), (p) => tick(done + (share[k] - done) * p)); done = share[k]; if (k) return;
      // A LUT mixes the channels of a picture, the matrix those of light: free curves may get closer than one weighting does
      if (mono === 'neutral') { const free = run(set, got.v, { matrix: true }, M.tables(), null); if (free.cost < got.cost) { got = free; tied = ''; } }
      if (!mono) { const curves = run(set, first, { matrix: true }, M.tables(), null); if (curves.cost < got.cost) got = curves; } });
    // Rounded to what the camera holds, and the curves and the strength fitted once more to make up for that
    const raw = round(got.v), t = M.readBlock(M.writeBlock(raw)), cfg = { fixed: true, k: !mono, mono: tied }, last = run(set, got.v, cfg, t, (p) => tick(done + (1 - done) * p), 20);
    curves(raw, last.v); tick(1);
    return { block: M.writeBlock(raw), mono };
  }
  function curves(raw, v) {
    const t = fill(M.tables(), v, { fixed: true }); raw.gamma = Array.from(t.gamma, (x) => M.roundEven(x * 4095)); raw.tone = Array.from(t.tone, (x) => M.roundEven(x * 1023));
    raw.cb = Math.round(v[AT.k] * 144); raw.cr = Math.round(v[AT.k] * 182); return raw;
  }
  function round(v) {
    const m = diagonal(v.subarray(AT.off, AT.off + 6)).map((x) => M.roundEven(x * 128)); for (let r = 0; r < 3; r++) m[4 * r] += 128 - m[3 * r] - m[3 * r + 1] - m[3 * r + 2];
    const q = (x) => Math.max(-64, Math.min(63, M.roundEven(x * 64)));
    return curves({ m, sec: M.H0.map((_, s) => ({ h0: M.roundEven(v[AT.h0 + s] * TURN / 360) % TURN, hw: Math.max(1, Math.min(TURN - 1, M.roundEven(v[AT.hw + s] * TURN / 360))), add: [0, 1, 2].map((op) => M.roundEven(v[AT.add + 12 * op + s] * UNIT[op])),
      ph: [0, 1, 2].map(() => M.HUE64[s]), pc: [0, 1, 2].map((op) => Array.from({ length: 16 }, (_2, n) => q(v[AT.pc + 192 * op + 16 * s + n]))), py: new Array(16).fill(63) })) }, v);
  }
  return { fit, colours, chart, _: { run, chain, layout, fill, start, AT, rules } };
})();
if (typeof module !== 'undefined') module.exports = Fit;
