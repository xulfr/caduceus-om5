// LUTs (.cube) as looks for the OM-5: reading them, one over the other at a strength each, and what they expect at their
// input. The colour tables are fitted to the result in fit.js. Nothing leaves the browser.
'use strict';
const LUT = (() => {
  const M = typeof module !== 'undefined' ? require('./isp.js') : ISP, LAYERS = 4, BYTES = 32 * 1024 * 1024, { W } = M;

  // ---------------------------------------------------------------- the file
  /** { title, size, table, min, span, base }; base: what the file says it was made for, '' when it does not */
  function parse(text) {
    let title = '', size = 0, table = null, n = 0, min = [0, 0, 0], max = [1, 1, 1], base = '';
    text.split(/\r\n|\r|\n/).forEach((raw, k) => {
      const s = raw.trim(), bad = (why) => { throw new Error(`Line ${k + 1}: ${why}`); }; if (!s) return;
      if (s[0] === '#') { const m = /LUMIXPHOTOSTYLE\s+(\S+)/i.exec(s); if (m) base = /V-?LOG/i.test(m[1]) ? 'vlog' : 'picture'; return; }
      const [key, ...v] = s.split(/\s+/), num = v.map(Number), good = (list, c) => list.length === c && list.every(Number.isFinite);
      if (/^[-+.\d]/.test(key)) {
        const row = [Number(key), ...num]; if (!table) bad('colours before the size of the LUT.'); if (!good(row, 3)) bad('three numbers were expected.'); if (n + 3 > table.length) bad('more colours than the LUT\'s size says.');
        table.set(row, n); n += 3;
      } else if (key === 'TITLE') title = s.slice(5).replace(/"/g, ' ').replace(/\s+/g, ' ').trim();
      else if (key === 'LUT_1D_SIZE') bad('this is a 1D LUT, or has one in front. Only plain 3D LUTs can be read.');
      else if (key === 'LUT_3D_SIZE') { if (table || !good(num, 1) || !Number.isInteger(num[0]) || num[0] < 2 || num[0] > 129) bad('not a size from 2 to 129.'); size = num[0]; table = new Float32Array(3 * size ** 3); }
      else if (key === 'DOMAIN_MIN' || key === 'DOMAIN_MAX') { if (!good(num, 3)) bad('three numbers were expected.'); if (key === 'DOMAIN_MIN') min = num; else max = num; }
      else if (key === 'LUT_3D_INPUT_RANGE') { if (!good(num, 2)) bad('two numbers were expected.'); min = Array(3).fill(num[0]); max = Array(3).fill(num[1]); }
    });
    if (!table) throw new Error('This is not a 3D LUT in the .cube format.');
    if (n !== table.length) throw new Error(`The file is not whole: ${n / 3} of ${table.length / 3} colours.`);
    const span = max.map((v, c) => v - min[c]); if (span.some((v) => !(v > 0))) throw new Error('The range of the LUT\'s input is empty.');
    return { title, size, table, min, span, base: base || guess(text.slice(0, 4000)) };
  }
  const guess = (head) => { const t = head.toLowerCase(); return /v-?log|varicam/.test(t) ? 'vlog' : /s-?log\s?3/.test(t) ? 'slog3' : /f-?log\s?2/.test(t) ? 'flog2' : /log-?c/.test(t) ? 'logc' : ''; };

  /** The LUT at a colour; between its places in three directions */
  function sample(l, rgb, o = [0, 0, 0]) {
    const { size: n, table: t, min, span } = l, top = n - 1, p = (c) => { const v = (rgb[c] - min[c]) / span[c]; return v > 0 ? (v < 1 ? v * top : top) : 0; };
    const x = p(0), y = p(1), z = p(2), i = Math.min(n - 2, x | 0), j = Math.min(n - 2, y | 0), k = Math.min(n - 2, z | 0), a = x - i, b = y - j, c = z - k, at = 3 * ((k * n + j) * n + i), dy = 3 * n, dz = dy * n;
    for (let q = 0; q < 3; q++) {
      const e = at + q, f = (s) => (t[s] + (t[s + 3] - t[s]) * a), g = (s) => { const u = f(s); return u + (f(s + dy) - u) * b; }, u = g(e);
      o[q] = u + (g(e + dz) - u) * c;
    }
    return o;
  }
  /** A function of R G B (0..1) as a LUT, to run a picture through it quickly */
  function bake(fn, size = 33) {
    const table = new Float32Array(3 * size ** 3), top = size - 1; let n = 0;
    for (let b = 0; b < size; b++) for (let g = 0; g < size; g++) for (let r = 0; r < size; r++) { table.set(fn([r / top, g / top, b / top]), n); n += 3; }
    return { size, table, min: [0, 0, 0], span: [1, 1, 1] };
  }

  // ---------------------------------------------------------------- a finished picture and the light it was made from
  // A plain camera picture, our own curve: five numbers chosen so that greys come out within 3 of 255 of the camera's Natural.
  // Light is linear BT.709 with middle grey at 0.18; the camera holds 2.4 before it clips
  const A = 0.934, B = 1.4755, K = 2.36, WHITE = 0.18 / M.GREY, STRONG = 1.1, curve = (x) => x ** A / (x ** (A * B) + K) ** (1 / B), FULL = 1 / curve(1 / M.GREY);
  const shown = (v) => (v <= 0 ? 0 : v >= WHITE ? 1 : FULL * curve(v / 0.18)), lit = (v) => { if (v <= 0) return 0; if (v >= 1) return WHITE; const q = (v / FULL) ** B; return 0.18 * (q * K / (1 - q)) ** (1 / (A * B)); };
  const stronger = (rgb, by) => { const y = W[0] * rgb[0] + W[1] * rgb[1] + W[2] * rgb[2]; return rgb.map((v) => y + (v - y) * by); };
  const clip = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
  const picture = (light) => stronger(light.map(shown), STRONG).map(clip), light = (rgb) => stronger(rgb, 1 / STRONG).map(lit);

  // ---------------------------------------------------------------- what a LUT takes: a finished picture, or a log curve and its colours
  const primaries = (x) => { const m = [0, 2, 4].map((k) => [x[k] / x[k + 1], 1, (1 - x[k] - x[k + 1]) / x[k + 1]]), t = [0, 1, 2].flatMap((r) => m.map((c) => c[r])), s = M.apply(M.inv(t), [0.3127 / 0.329, 1, 0.3583 / 0.329]); return t.map((v, k) => v * s[k % 3]); };
  const from709 = (x) => M.mul(M.inv(primaries(x)), M.M709), l10 = Math.log10;
  const BASES = {
    picture: { name: 'A finished picture (Standard, Natural, Portrait, sRGB)' },
    vlog: { name: 'V-Log (Panasonic)', to: from709([0.73, 0.28, 0.165, 0.84, 0.1, -0.03]), log: (v) => (v < 0.01 ? 5.6 * v + 0.125 : 0.241514 * l10(v + 0.00873) + 0.598206) },
    slog3: { name: 'S-Log3 (Sony, S-Gamut3.Cine)', to: from709([0.766, 0.275, 0.225, 0.8, 0.089, -0.087]), log: (v) => (v >= 0.01125 ? (420 + l10((v + 0.01) / 0.19) * 261.5) / 1023 : (v * (171.2102946929 - 95) / 0.01125 + 95) / 1023) },
    flog2: { name: 'F-Log2 (Fujifilm)', to: from709([0.708, 0.292, 0.17, 0.797, 0.131, 0.046]), log: (v) => (v >= 0.000889 ? 0.245281 * l10(5.555556 * v + 0.064829) + 0.384316 : 8.799461 * v + 0.092864) },
    logc: { name: 'LogC3 (ARRI, EI 800)', to: from709([0.684, 0.313, 0.221, 0.848, 0.0861, -0.102]), log: (v) => (v > 0.010591 ? 0.24719 * l10(5.555556 * v + 0.052272) + 0.385537 : 5.367655 * v + 0.092809) },
  };

  // ---------------------------------------------------------------- the whole look
  const PLAIN = { contrast: 0, highlights: 0, shadows: 0, saturation: 0 }, STEP = 0.02;
  /** A camera's own settings under the LUTs, -5..5: our guess at their strength */
  function adjust(rgb, s) {
    if (!(s.contrast || s.highlights || s.shadows || s.saturation)) return rgb;
    const y = clip(W[0] * rgb[0] + W[1] * rgb[1] + W[2] * rgb[2]), by = 1 + 0.08 * s.saturation;
    const to = clip(y + STEP * (s.contrast * Math.sin(2 * Math.PI * (y - 0.5)) + 6.75 * (s.shadows * y * (1 - y) ** 2 + s.highlights * y * y * (1 - y))));
    return rgb.map((v) => clip(to + (v - y) * by));
  }
  /** look: { base, settings, layers: [{ lut, amount 0..100 }] }. The function from light (linear BT.709, grey 0.18) to R G B */
  function maker({ base, settings = PLAIN, layers }) {
    const b = BASES[base], on = layers.filter((l) => l.amount > 0), o = [0, 0, 0];
    return (x) => {
      let v = b.log ? M.apply(b.to, x).map((c) => clip(b.log(Math.max(0, c)))) : adjust(picture(x), settings);
      for (const { lut, amount } of on) { sample(lut, v, o); const a = amount / 100; v = [v[0] + (o[0] - v[0]) * a, v[1] + (o[1] - v[1]) * a, v[2] + (o[2] - v[2]) * a]; }
      return v.map(clip);
    };
  }
  /** What fit.js takes: the same from the light in front of the camera's colour stage */
  const target = (look) => { const f = maker(look); return (x) => f(M.scene(x).map((v) => Math.max(0, v))); };
  /** A finished photo as the look makes it, and as the OM-5 makes it with tables (a block): LUTs to run pictures through */
  const wanted = (look) => { const f = maker(look); return bake((rgb) => f(light(rgb))); };
  const camera = (block) => { const t = M.readBlock(block); return bake((rgb) => M.rgb(t, M.light(light(rgb)))); };

  // ---------------------------------------------------------------- how close, on the pixels of photos (R G B A)
  const HUES = [['reds', 15], ['skin tones and oranges', 70], ['yellows', 105], ['greens', 165], ['cyans', 230], ['blues', 295], ['purples and pinks', 345], ['reds', 361]];
  /** { mean, high (19 of 20 are under it), worst: the colours furthest off, [name, mean] or null } */
  function closeness(photos, a, b) {
    const all = [], by = {};
    for (const d of photos) for (let i = 0; i + 3 < d.length; i += 4) {
      const p = [d[i] / 255, d[i + 1] / 255, d[i + 2] / 255], e = M.de2000(M.lab(sample(a, p)), M.lab(sample(b, p))), l = M.lab(p), c = Math.hypot(l[1], l[2]); all.push(e);
      const h = (Math.atan2(l[2], l[1]) * 180 / Math.PI + 360) % 360, name = c < 10 ? (l[0] < 25 ? 'deep shadows' : 'greys') : HUES.find((q) => h < q[1])[0]; (by[name] = by[name] || [0, 0])[0] += e; by[name][1]++;
    }
    all.sort((x, y) => x - y); const worst = Object.entries(by).filter(([, v]) => v[1] > all.length / 100).map(([k, v]) => [k, v[0] / v[1]]).sort((x, y) => y[1] - x[1])[0];
    return { mean: all.reduce((x, y) => x + y, 0) / all.length, high: all[Math.floor(0.95 * (all.length - 1))], worst: worst || null };
  }

  // ---------------------------------------------------------------- a recipe as people post it for a Lumix
  /** { settings, amounts, names, mode (of the white balance), wb, grain, sharpness } for what the text names, or null when it names nothing */
  function recipe(text) {
    const num = (k) => { const m = new RegExp(`^\\s*${k}\\s*:\\s*([-+−±]?\\s*\\d+)`, 'im').exec(text); return m ? Number(m[1].replace(/\s|±/g, '').replace('−', '-')) : null; }, five = (v) => Math.max(-5, Math.min(5, v || 0));
    const keys = ['contrast', 'highlights?', 'shadows?', 'saturation'].map(num), lut = [1, 2].map((k) => (new RegExp(`^\\s*LUT\\s*${k}\\s*:\\s*(.+)$`, 'im').exec(text) || [])[1]), amounts = [1, 2].map((k) => num(`LUT\\s*${k}\\s*Opacity`));
    if (keys.concat(amounts).every((v) => v === null) && !lut.some(Boolean)) return null;
    const wb = (k) => { const m = new RegExp(`\\b${k}\\s*:\\s*\\+?(\\d+)`).exec((/^\s*White Balance\s*:(.*)$/im.exec(text) || [])[1] || ''); return m ? Number(m[1]) : 0; }, grain = (/^\s*Grain\s*:\s*(\w+)/im.exec(text) || [])[1];
    const shift = [wb('A') - wb('B'), wb('G') - wb('M')].map((v) => Math.max(-7, Math.min(7, v))), sharp = num('Sharpness');
    const line = (/^\s*White Balance\s*:(.*)$/im.exec(text) || [])[1] || '', mode = /AWB|auto/i.test(line) ? 'auto' : /daylight/i.test(line) ? 'daylight' : /shade/i.test(line) ? 'shade' : /cloud/i.test(line) ? 'cloudy' : null;
    return { mode, settings: { contrast: five(keys[0]), highlights: five(keys[1]), shadows: five(keys[2]), saturation: five(keys[3]) }, names: lut.map((s) => (s ? s.replace(/\s+by\s.*$/i, '').trim() : '')), amounts: amounts.map((v) => (v === null ? 100 : Math.max(0, Math.min(100, v)))),
      wb: shift.some(Boolean) ? shift : null, grain: { low: 1, standard: 2, std: 2, high: 3 }[(grain || '').toLowerCase()] || 0, sharpness: Math.max(-5, Math.min(2, sharp || 0)) };
  }
  return { LAYERS, BYTES, PLAIN, BASES, parse, sample, bake, picture, light, maker, target, wanted, camera, closeness, recipe };
})();
if (typeof module !== 'undefined') module.exports = LUT;
