// PRE and POST module for sess.mjs (tests/run_gpu_wheel.py): GPU probe g1 in OM-Emu, the GUI half and a bench of the
// renderer. Emulator only: OM-Emu runs neither the camera's second CPU nor its graphics engine.
//
// PRE mounts the card and counts, from the start: the GUI's Color Creator drawing orders on their way to the camera
// side (START at 0x6030f09a, the order send at 0x608882f9; research/OM5II-OMKIT-GPU-EDITORS-2026-11-28.md, probe 2)
// and gpu.s gv_item (GPU_ITEM, its address in this build); GPU_WATCH: one more address to count (the CPU wheel's loop).
// POST prints "GPU {json}": those counts, the shared block (gpu_sh_u), the panel's background bytes; with GPU_BENCH set
// it then runs the card block's gw_draw as gv_c3d would, with the firmware's OpenVG answered by tests/gpu_vg_standin.mjs
// and C3D_MAIN's surface size set to 256 x 256 (that task never runs here), and writes the frame to GPU_BENCH (PNG).
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import { pathToFileURL } from 'node:url';

const SH = 0xa3710040;
const START = 0x6030f09a, SEND = 0x608882f9;
let ctl = 0, rows = [], start = 0, send = 0, items = 0, panel = 0, ring = null, watched = 0;   // panel: a3 at gv_item (registers d0..d3, a0..a3)

function png(file, rgba, w, h) {
  const crc = (buf) => { let c = ~0; for (const b of buf) { c ^= b; for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xedb88320 & -(c & 1)); } return ~c >>> 0; };
  const chunk = (type, data) => { const t = Buffer.from(type), len = Buffer.alloc(4), c = Buffer.alloc(4);
    len.writeUInt32BE(data.length); c.writeUInt32BE(crc(Buffer.concat([t, data]))); return Buffer.concat([len, t, data, c]); };
  const raw = Buffer.alloc(h * (4 * w + 1));
  for (let y = 0; y < h; y++) Buffer.from(rgba.buffer, rgba.byteOffset + 4 * w * y, 4 * w).copy(raw, y * (4 * w + 1) + 1);
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 6;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr),
    chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}

export default async function (g) {
  const M = g.__M;
  if (!g.__gpu) {
    g.__gpu = true;
    M.dbgWrite(0x61e43b88, new Uint8Array([0, 0xf0, 0, 0]));   // the card mounted (as tests/ui_activity.mjs)
    const item = Number(process.env.GPU_ITEM), watch = Number(process.env.GPU_WATCH ?? 0), pages = Number(process.env.GPU_PAGES ?? 0);
    M.setExecTrace((pc) => { if (ring) { ring.push(pc); if (ring.length > 40) ring.shift(); } if (pc === START) start++; else if (pc === SEND) send++; else if (pc === item) { items++; panel = M.getRegs()[7] >>> 0; if (process.env.GPU_ROWS) { const rd = (a) => Buffer.from(M.dbgRead(a >>> 0, 4)).readUInt32LE();
        const s0 = rd(0x61e588f4), s1 = s0 ? rd(s0) : 0, ed = s1 ? rd(s1 + 76) : 0;   // scr_obj -> +0 -> +76: the colour editor
        rows.push([...M.dbgRead(panel + 1068, 12)].join('') + ' ed=' + ed.toString(16) + (ed ? ' t=' + Buffer.from(M.dbgRead(ed + 120, 2)).readUInt16LE() : '')); } } else if (pc === watch) watched++; else if (pc === pages) ctl = M.getRegs()[7] >>> 0; });
    return;
  }
  const words = [...Array(32)].map((_, i) => Buffer.from(M.dbgRead(SH + 4 * i, 4)).readUInt32LE());
  const bg = panel ? [...M.dbgRead(panel + 4278 + 8, 5)] : null, flag = panel ? M.dbgRead(panel + 17, 1)[0] : null;
  const gui = [...M.dbgRead(0xa234f838, 2)];
  const diag = [0, 4].map((o) => Buffer.from(M.dbgRead(0xa37100c0 + o, 4)).readUInt32LE());   // gpu_init's record: tag, step
  let child6 = null;   // the direct screen's child 6 (Color Creator's own page): visible? (vtable +80)
  if (ctl) { const rd = (a) => Buffer.from(M.dbgRead(a >>> 0, 4)).readUInt32LE();
    const c = g.__call(0x60dad302, { a0: ctl, d0: 6 }, [0, 0]).a0 >>> 0;
    if (c) child6 = g.__call(rd(rd(c) + 80), { a0: c }, [0, 0]).d0 & 0xff; }
  const out = { child6, rows, start, send, items, watched, panel, sh: words, panel_bg: bg, panel_17: flag, gui, diag };
  if (process.env.GPU_BENCH) {
    const { installVg } = await import(pathToFileURL(path.resolve(path.dirname(new URL(import.meta.url).pathname), 'gpu_vg_standin.mjs')).href);
    M.dbgWrite(0x625b475c, new Uint8Array([0, 1, 0, 0, 0, 1, 0, 0]));   // C3D_MAIN's surface: 256 x 256
    let frame = null;
    const st = installVg(g.__lab, { onSwap: (px, w, h) => { frame = { px, w, h }; } });
    const before = words[8];
    console.log('GPU-PRE ' + JSON.stringify(out));
    let r; if (process.env.GPU_RING) ring = [];
    try { r = g.__call(words[2], {}, [0, 0]); }
    catch (e) { console.log('GPU-BENCH-FAULT ' + JSON.stringify({ calls: Object.fromEntries(st.calls), swaps: st.swaps, ring: (ring ?? []).map((x) => (x >>> 0).toString(16)), error: String(e).slice(0, 300) })); throw e; }
    out.bench = { ret: r.d0 >>> 0, swaps: st.swaps, calls: Object.fromEntries(st.calls), unknown: st.unknown,
      drawn: Buffer.from(M.dbgRead(SH + 32, 4)).readUInt32LE() - before, gui_seen: Buffer.from(M.dbgRead(SH + 44, 4)).readUInt32LE() };
    if (frame) png(process.env.GPU_BENCH, frame.px, frame.w, frame.h);
  }
  console.log('GPU ' + JSON.stringify(out));
  console.log('ASSERTIONS passed');
}
