// The preview's colour numbers (sector centres and widths, the gains fitted to a camera, the WB gains) are those of
// Caduceus for OM-3's LookLab (androidfanman/caduceus-om3, webapp/src/preview.ts, Apache-2.0), which fitted them to
// the OM-3. The OM-5 Mark II has the same colour engine as far as this project knows, but nothing here has been
// compared with an OM-5 photo: the preview shows direction and rough strength only.
'use strict';
// ---------------------------------------------------------------- preview
const CENTRE = [12197, 9466, 8192, 6736, 3095, 30401, 28945, 27489, 24212, 20753, 16111, 15019].map((w) => (w / 32768) * 360);
const WIDTH = [3823, 5461, 3959, 2685, 5006, 9057, 6872, 2867, 4642, 6690, 8055, 5643].map((w) => (w / 32768) * 360);
const CAL = { gainPos: [306, 171, 618, 256, 517, 32, 622, 428, 724, 254, 250, 812], gainNeg: [988, 327, 1032, 493, 560, 186, 568, 474, 980, 389, 233, 498],
  hueDown: [19.3, 6.5, 10.1, 5.5, 7.4, 0.0, 7.5, 6.4, 19.0, 12.6, 0.0, 3.6], hueUp: [17.2, 6.7, 13.7, 5.5, 11.9, 0.1, 7.1, 7.7, 21.2, 6.4, 2.9, 5.5],
  light: 2.44, wbAB: [0.0379, 0.0118, -0.0129], wbGM: [-0.0097, 0.0181, -0.0131] };
const L_LUT = [-300, -250, -200, -150, -100, -50, -25, 0, 25, 50, 100, 150, 200, 250, 300];
const BINS = 720, ANGLE_OFFSET = 15, SAT_SCALE = 1.5;
const DEC = new Float32Array(256).map((_, i) => { const x = i / 255; return x <= 0.04045 ? x / 12.92 : Math.pow((x + 0.055) / 1.055, 2.4); });
const ENC = new Float32Array(4097).map((_, i) => { const x = i / 4096; return x <= 0.0031308 ? 12.92 * x : 1.055 * Math.pow(x, 1 / 2.4) - 0.055; });
const enc = (x) => ENC[Math.max(0, Math.min(4096, (x * 4096 + 0.5) | 0))];
const clamp01 = (x) => (x < 0 ? 0 : x > 1 ? 1 : x);

function sectorLut(f) {
  const hue = f.hue.map((v) => -v);                       // the engine's sign is the camera's negated
  const satMul = new Float32Array(BINS), shift = new Float32Array(BINS), lsum = new Float32Array(BINS);
  const sc = f.sat.map((s, k) => (s * (s >= 0 ? CAL.gainPos[k] : CAL.gainNeg[k])) / 5 * SAT_SCALE);
  const deg = hue.map((v, k) => (v >= 0 ? CAL.hueDown[k] : CAL.hueUp[k]));
  const centre = CENTRE.map((c) => (c + ANGLE_OFFSET) % 360), w = new Float64Array(12);
  for (let b = 0; b < BINS; b++) {
    const h = (b + 0.5) * (360 / BINS); let sum = 0;
    for (let k = 0; k < 12; k++) { const d = ((h - centre[k] + 540) % 360) - 180, x = Math.max(-1, Math.min(1, d / Math.max(WIDTH[k], 1))); w[k] = Math.max(0, Math.cos(x * Math.PI / 2)); sum += w[k]; }
    let s = 0, hs = 0, l = 0;
    for (let k = 0; k < 12; k++) { const wk = sum > 1e-6 ? w[k] / sum : 1 / 12; s += wk * sc[k]; hs += wk * hue[k] * deg[k]; l += wk * L_LUT[Math.max(-7, Math.min(7, f.light[k])) + 7] * CAL.light; }
    satMul[b] = Math.max(0, Math.min(3, 1 + s / 1000)); shift[b] = (hs * Math.PI) / 180; lsum[b] = l / 4096;
  }
  return { satMul, shift, lsum };
}

/** Luminance curve: Contrast as a gentle S, then Shadows / Midtones / Highlights as three overlapping lifts (our own
 *  approximation of the camera's tone curve; 7 steps move a region by about a sixth of the range). */
function toneLut(f) {
  const lut = new Float32Array(1025), k = 0.024;
  for (let i = 0; i <= 1024; i++) {
    let y = i / 1024;
    y = clamp01(y + 0.5 * 0.035 * f.contrast * Math.sin(2 * Math.PI * (y - 0.5)));
    const sh = Math.pow(1 - y, 2) * y * 6.75, hi = Math.pow(y, 2) * (1 - y) * 6.75, mid = Math.pow(4 * y * (1 - y), 1.5);
    lut[i] = clamp01(y + k * (f.shadows * sh + f.midtones * mid + f.highlights * hi));
  }
  return lut;
}

function render(src, dst, f) {
  const { width: w, height: h } = src, s = src.data, d = dst.data, n = w * h;
  const ab = f.wb ? f.wb[0] : 0, gm = f.wb ? f.wb[1] : 0, wb = ab || gm;
  const g = [0, 1, 2].map((c) => 1 + CAL.wbAB[c] * ab + CAL.wbGM[c] * gm);
  const lut = sectorLut(f), tl = toneLut(f);
  const all = 1 + (f.csat || 0) / 20;                       // Saturation: the gains of Cb and Cr
  const cx = w / 2, cy = h / 2, rr = cx * cx + cy * cy, shade = f.shading * 0.07;
  for (let i = 0; i < n; i++) {
    const p = i * 4;
    let r, gg, b;
    if (wb) { r = enc(DEC[s[p]] * g[0]); gg = enc(DEC[s[p + 1]] * g[1]); b = enc(DEC[s[p + 2]] * g[2]); } else { r = s[p] / 255; gg = s[p + 1] / 255; b = s[p + 2] / 255; }
    let y = 0.299 * r + 0.587 * gg + 0.114 * b, cb = -0.168736 * r - 0.331264 * gg + 0.5 * b, cr = 0.5 * r - 0.418688 * gg - 0.081312 * b;
    y = tl[Math.max(0, Math.min(1024, (y * 1024 + 0.5) | 0))];
    cb *= all; cr *= all;
    const chroma = Math.hypot(cb, cr);
    if (chroma > 1e-5) {
      let hd = (Math.atan2(cr, cb) * 180) / Math.PI; if (hd < 0) hd += 360;
      const bin = Math.min(BINS - 1, (hd * (BINS / 360)) | 0), ang = (hd * Math.PI) / 180 + lut.shift[bin], ch = chroma * lut.satMul[bin];
      y += lut.lsum[bin] * Math.min(1, chroma / 0.25); cb = ch * Math.cos(ang); cr = ch * Math.sin(ang);
    }
    if (shade) { const x = (i % w) - cx, yy = ((i / w) | 0) - cy, q = (x * x + yy * yy) / rr; y *= 1 + shade * q * q; }
    d[p] = clamp01(y + 1.402 * cr) * 255 + 0.5; d[p + 1] = clamp01(y - 0.344136 * cb - 0.714136 * cr) * 255 + 0.5; d[p + 2] = clamp01(y + 1.772 * cb) * 255 + 0.5; d[p + 3] = 255;
  }
}
