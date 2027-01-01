// The preview: what the OM-5's colour tables do to a photo (tables.js, isp.js), for a recipe, a film and a LUT alike. The photo is a
// finished picture, so it is taken back to about the light it was made from, goes through the recipe's tables and through the
// camera's plain ones, and the difference goes on the photo: a recipe with nothing set leaves it as it is. Nothing here has been
// held against photos of the camera yet. How a white balance step looks is from Caduceus for OM-3's LookLab
// (androidfanman/caduceus-om3, webapp/src/preview.ts, Apache-2.0), fitted to an OM-3.
'use strict';
const Preview = (() => {
  const node = typeof module !== 'undefined', I = node ? require('./isp.js') : ISP, L = node ? require('./lut.js') : LUT, T = node ? require('./tables.js') : Tables;
  const SIZE = 25, AMBER = [0.0379, 0.0118, -0.0129], GREEN = [-0.0097, 0.0181, -0.0131];
  let grid = null;
  function start() {                                       // the grid's colours as light, and as the camera shows them with nothing set
    const t = I.readBlock(T.STOCK), x = [], own = new Float32Array(3 * SIZE ** 3), top = SIZE - 1;
    for (let b = 0; b < SIZE; b++) for (let g = 0; g < SIZE; g++) for (let r = 0; r < SIZE; r++) { const l = I.light(L.light([r / top, g / top, b / top])); own.set(I.rgb(t, l), 3 * x.length); x.push(l); }
    return { x, own };
  }
  /** What a recipe adds to each colour: n: a note (photocode.js), film: its film's tables or null */
  function change(n, film) {
    grid = grid || start();
    const t = I.readBlock(T.build(n, film)), table = new Float32Array(grid.own.length), o = [0, 0, 0];
    grid.x.forEach((l, k) => { I.rgb(t, l, o); for (let c = 0; c < 3; c++) table[3 * k + c] = o[c] - grid.own[3 * k + c]; });
    return { size: SIZE, table, min: [0, 0, 0], span: [1, 1, 1] };
  }
  const gains = (wb) => [0, 1, 2].map((c) => 1 + (wb ? AMBER[c] * wb[0] + GREEN[c] * wb[1] : 0));
  const clip = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
  /** One colour (R G B, 0..1) through it */
  function colour(by, rgb, wb, o = [0, 0, 0]) {
    const g = wb ? gains(wb) : null, p = g ? rgb.map((v, c) => clip(I.encode(I.decode(v) * g[c]))) : rgb; L.sample(by, p, o);
    for (let c = 0; c < 3; c++) o[c] = clip(p[c] + o[c]); return o;
  }
  /** The picture src into dst; look: { wb: [A/B, G/M] or null, shading } */
  function paint(src, dst, by, { wb = null, shading = 0 } = {}) {
    const { width: w, height: h } = src, s = src.data, d = dst.data, g = gains(wb), to = g.map((k) => Float32Array.from({ length: 256 }, (_, i) => clip(wb ? I.encode(I.decode(i / 255) * k) : i / 255)));
    const p = [0, 0, 0], o = [0, 0, 0], cx = w / 2, cy = h / 2, far = cx * cx + cy * cy;
    for (let i = 0, k = 0; k < w * h; k++, i += 4) {
      for (let c = 0; c < 3; c++) p[c] = to[c][s[i + c]];
      L.sample(by, p, o); let m = 1;
      if (shading) { const x = k % w - cx, y = (k / w | 0) - cy, q = (x * x + y * y) / far; m += shading * 0.07 * q * q; }
      for (let c = 0; c < 3; c++) d[i + c] = 255 * clip((p[c] + o[c]) * m);
      d[i + 3] = 255;
    }
  }
  /** The recipe as a LUT (lut.js), to go under or over others */
  const asLut = (by, wb) => L.bake((rgb) => colour(by, rgb, wb));
  return { change, colour, paint, asLut };
})();
if (typeof module !== 'undefined') module.exports = Preview;
