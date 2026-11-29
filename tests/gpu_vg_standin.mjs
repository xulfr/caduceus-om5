// A software stand-in for the OM-5 Mark II's (E148 1.1) OpenVG / EGL entries that cardblock/gpu.s calls, so the GPU
// wheel renderer (cardblock/c/gpu_wheel.c, compiled) can be run in OM-Emu, which has no second CPU and no GPU. Used by
// tests/gpu_assert.mjs. A bench of the drawing only: it says nothing about the camera's graphics engine.
//
// Derived from tools/om-emu-c3d/c3d/c3dvg.mjs of nsud-dev/olympus-firmware-notes (the E-M5 III's c3d stand-in),
// Copyright (c) 2026 the contributors, MIT License:
//   Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
//   documentation files (the "Software"), to deal in the Software without restriction, including without limitation
//   the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and
//   to permit persons to whom the Software is furnished to do so, subject to the following conditions: The above
//   copyright notice and this permission notice shall be included in all copies or substantial portions of the
//   Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT
//   LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT
//   SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
//   CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
//   IN THE SOFTWARE.
// Changed for Caduceus (2026-11-29): E148's entry addresses (OMKit's fw.ld, the entries past their prologue, as
// cardblock/gpu.s calls them with `call`), vgSetColor added, the calls our renderer does not use dropped (images,
// VGU, EGL set-up), only move / line / close segments, the surface kept top-down RGBA.
// Arguments as the firmware's call sites pass them (cardblock/gpu.s): integers d0, d1; pointers and floats then a0, a1.

const ENTRY = {
  0x613dab09: 'vgCreatePath', 0x613dab37: 'vgClearPath', 0x613dabd5: 'vgAppendPathData', 0x613dacf8: 'vgDrawPath',
  0x613dab53: 'vgDestroyPath', 0x613dad41: 'vgCreatePaint', 0x613dadc0: 'vgSetColor', 0x613dad89: 'vgSetPaint',
  0x613dad5a: 'vgDestroyPaint', 0x613da315: 'vgSeti', 0x613da331: 'vgSetfv', 0x613da2f9: 'vgSetf',
  0x613da235: 'vgLoadIdentity', 0x613daad8: 'vgClear', 0x60ccf0f8: 'eglSwapBuffers',
};
const f32 = new Float32Array(1), u32v = new Uint32Array(f32.buffer);
const fl = (bits) => { u32v[0] = bits >>> 0; return f32[0]; };

export function installVg(lab, opts = {}) {
  const sim = lab.sim, u32 = (a) => sim.u32(a >>> 0), rd = (a, n) => sim.read(a >>> 0, n);
  const st = { next: 0x100, objs: new Map(), params: new Map(), fill: 0, stroke: 0, clear: [0, 0, 0, 0],
    w: opts.w ?? 256, h: opts.h ?? 256, surf: null, swaps: 0, calls: new Map(), unknown: 0 };
  const surface = () => { if (!st.surf) st.surf = new Float32Array(st.w * st.h * 4); return st.surf; };
  const handle = (o) => { const k = st.next++; st.objs.set(k, o); return k; };
  const ret = (r, v = 0) => lab.finish(r, { d0: v >>> 0, a0: v >>> 0 });
  const NCOORD = { 0: 0, 2: 2, 4: 2 };

  const flatten = (p) => {   // move / line / close only (all the renderer uses)
    const polys = []; let cur = null, k = 0; const c = p.coords;
    for (const seg of p.segs) {
      const cmd = seg & 0x1e;
      if (cmd === 0) { if (cur) cur.closed = true; cur = null; }
      else if (cmd === 2) { cur = { pts: [c[k], c[k + 1]], closed: false }; polys.push(cur); k += 2; }
      else if (cmd === 4) { if (!cur) { cur = { pts: [], closed: false }; polys.push(cur); } cur.pts.push(c[k], c[k + 1]); k += 2; }
      else { st.unknown++; k += NCOORD[cmd] ?? 0; }
    }
    return polys;
  };
  const strokePolys = (polys, w) => { const out = [], r = w / 2;
    for (const p of polys) { const q = p.pts.slice(); if (p.closed) q.push(q[0], q[1]);
      for (let i = 0; i + 3 < q.length; i += 2) { const x0 = q[i], y0 = q[i + 1], x1 = q[i + 2], y1 = q[i + 3];
        const dx = x1 - x0, dy = y1 - y0, l = Math.hypot(dx, dy); if (!l) continue; const nx = -dy / l * r, ny = dx / l * r;
        out.push({ pts: [x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny], closed: true }); }
      for (let i = 0; i + 1 < q.length; i += 2) { const disc = []; for (let a = 0; a < 12; a++) disc.push(q[i] + r * Math.cos(a * Math.PI / 6), q[i + 1] + r * Math.sin(a * Math.PI / 6)); out.push({ pts: disc, closed: true }); }
    }
    for (const o of out) { const q = o.pts, n = q.length / 2; let a = 0; for (let i = 0; i < n; i++) { const j = (i + 1) % n; a += q[2 * i] * q[2 * j + 1] - q[2 * j] * q[2 * i + 1]; }
      if (a < 0) { const rev = []; for (let i = n - 1; i >= 0; i--) rev.push(q[2 * i], q[2 * i + 1]); o.pts = rev; } }
    return out; };
  // coverage raster, surface coordinates (OpenVG: y up), 4 x 4 samples, non-zero
  const raster = (polys, paint) => {
    const S = surface(), W = st.w, H = st.h, SS = 4; let minx = W, miny = H, maxx = 0, maxy = 0; const edges = [];
    for (const p of polys) { const q = p.pts, n = q.length / 2; for (let i = 0; i < n; i++) { const j = (i + 1) % n;
      const x0 = q[2 * i], y0 = q[2 * i + 1], x1 = q[2 * j], y1 = q[2 * j + 1]; if (y0 === y1) continue;
      edges.push(y0 < y1 ? [x0, y0, x1, y1, 1] : [x1, y1, x0, y0, -1]);
      minx = Math.min(minx, x0, x1); maxx = Math.max(maxx, x0, x1); miny = Math.min(miny, y0, y1); maxy = Math.max(maxy, y0, y1); } }
    if (!edges.length) return;
    const X0 = Math.max(0, Math.floor(minx)), X1 = Math.min(W - 1, Math.ceil(maxx)), Y0 = Math.max(0, Math.floor(miny)), Y1 = Math.min(H - 1, Math.ceil(maxy));
    if (X0 > X1 || Y0 > Y1) return;
    const bw = X1 - X0 + 1, cov = new Float32Array(bw);
    for (let py = Y0; py <= Y1; py++) {
      cov.fill(0);
      for (let sy = 0; sy < SS; sy++) { const yy = py + (sy + 0.5) / SS; const xs = [];
        for (const [x0, y0, x1, y1, d] of edges) if (yy >= y0 && yy < y1) xs.push([x0 + (yy - y0) * (x1 - x0) / (y1 - y0), d]);
        xs.sort((a, b) => a[0] - b[0]); let wnd = 0;
        for (let i = 0; i < xs.length; i++) { wnd += xs[i][1]; if (!wnd || i + 1 >= xs.length) continue; const xa = xs[i][0], xb = xs[i + 1][0];
          for (let sx = 0; sx < SS; sx++) { const off = (sx + 0.5) / SS; let s = Math.ceil(xa - off), e = Math.ceil(xb - off) - 1;
            s = Math.max(s, X0); e = Math.min(e, X1); for (let px = s; px <= e; px++) cov[px - X0] += 1 / (SS * SS); } } }
      for (let i = 0; i < bw; i++) if (cov[i] > 0) blend(S, (py * W + X0 + i) * 4, paint, Math.min(1, cov[i]));
    }
  };
  const blend = (S, o, c, k) => { const a = c[3] * k; if (a <= 0) return; const ia = 1 - a;   // premultiplied surface
    S[o] = c[0] * a + S[o] * ia; S[o + 1] = c[1] * a + S[o + 1] * ia; S[o + 2] = c[2] * a + S[o + 2] * ia; S[o + 3] = a + S[o + 3] * ia; };
  const paintColor = (h) => st.objs.get(h)?.color ?? [0, 0, 0, 1];
  // the frame at eglSwapBuffers: RGBA, straight alpha, top row first (OpenVG's y flipped)
  const swap = () => { const S = surface(), W = st.w, H = st.h, out = new Uint8Array(W * H * 4);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { const s = (y * W + x) * 4, d = ((H - 1 - y) * W + x) * 4, a = S[s + 3], k = a > 0 ? 1 / a : 0;
      out[d] = Math.round(Math.min(1, S[s] * k) * 255); out[d + 1] = Math.round(Math.min(1, S[s + 1] * k) * 255);
      out[d + 2] = Math.round(Math.min(1, S[s + 2] * k) * 255); out[d + 3] = Math.round(Math.min(1, a) * 255); }
    st.swaps++; if (opts.onSwap) opts.onSwap(out, W, H); };

  const H = {
    eglSwapBuffers: (r) => { swap(); ret(r, 1); },
    vgLoadIdentity: (r) => ret(r),
    vgSeti: (r) => { st.params.set(r.d0 >>> 0, r.d1 | 0); ret(r); },
    vgSetf: (r) => { st.params.set(r.d0 >>> 0, fl(r.d1)); ret(r); },
    vgSetfv: (r) => { const v = []; for (let i = 0; i < r.d1; i++) v.push(fl(u32(r.a0 + 4 * i))); st.params.set(r.d0 >>> 0, v);
      if ((r.d0 >>> 0) === 0x1121) st.clear = v.slice(0, 4); ret(r); },
    vgClear: (r) => { const S = surface(), x0 = r.d0 | 0, y0 = r.d1 | 0, w = r.a0 | 0, hh = r.a1 | 0, c = st.clear;
      for (let y = Math.max(0, y0); y < Math.min(st.h, y0 + hh); y++) for (let x = Math.max(0, x0); x < Math.min(st.w, x0 + w); x++) { const o = (y * st.w + x) * 4;
        S[o] = c[0] * c[3]; S[o + 1] = c[1] * c[3]; S[o + 2] = c[2] * c[3]; S[o + 3] = c[3]; } ret(r); },
    vgCreatePath: (r) => ret(r, handle({ dt: r.d1 & 3, scale: fl(r.a0), bias: fl(r.a1), segs: [], coords: [] })),
    vgClearPath: (r) => { const p = st.objs.get(r.d0); if (p) { p.segs = []; p.coords = []; } ret(r); },
    vgDestroyPath: (r) => { st.objs.delete(r.d0); ret(r); },
    vgAppendPathData: (r) => { const p = st.objs.get(r.d0); if (p) { const segs = Array.from(rd(r.a0, r.d1)); let n = 0;
      for (const s of segs) n += NCOORD[s & 0x1e] ?? 0;
      const b = rd(r.a1, 2 * n), dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
      for (let i = 0; i < n; i++) p.coords.push(dv.getInt16(2 * i, true) * p.scale + p.bias); p.segs.push(...segs); } ret(r); },
    vgDrawPath: (r) => { const p = st.objs.get(r.d0); if (p) { const polys = flatten(p);
      if (r.d1 & 2) raster(polys, paintColor(st.fill));
      if (r.d1 & 1) raster(strokePolys(polys, st.params.get(0x1110) ?? 1), paintColor(st.stroke)); } ret(r); },
    vgCreatePaint: (r) => ret(r, handle({ color: [0, 0, 0, 1] })),
    vgDestroyPaint: (r) => { st.objs.delete(r.d0); ret(r); },
    vgSetColor: (r) => { const o = st.objs.get(r.d0), c = r.d1 >>> 0; if (o) o.color = [c >>> 24, (c >>> 16) & 255, (c >>> 8) & 255, c & 255].map((v) => v / 255); ret(r); },
    vgSetPaint: (r) => { if (r.d1 & 2) st.fill = r.d0; if (r.d1 & 1) st.stroke = r.d0; ret(r); },
  };
  for (const [pc, name] of Object.entries(ENTRY)) {
    lab.hook_rt(Number(pc), (hle, r) => { st.calls.set(name, (st.calls.get(name) ?? 0) + 1); H[name](r); }, `GPU-VG ${name}`);
  }
  return st;
}
