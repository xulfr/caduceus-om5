// PRE module for tests/run_loader.py: set up the case, then start the flashed loader's task the way its FastEndCb
// hook does (OM-Emu does not run E148's FastEndCb; sess.mjs --ready has already published the section bits).
//   OM5_UNMOUNTED=1     leave the medium unmounted (the loader waits up to 10 s, then gives up)
//   OM5_LATE_MOUNT=MS   start the loader unmounted and mount the medium MS ms later (a card the camera mounts late)
//   OM5_MARK=1          the install marker of a start that crashed while installing (loader.s LD_MARK_U)
//   OM5_POKE=ADDR:HEX   write bytes into guest memory first (an image byte the table does not expect)
//   OM5_LDR_START=HEX   ldr_start's address (from the base's symbols); unset: nothing started
// OM-Emu does not model the cache controller: 0x608442e6 (drop data-cache lines) stops on its scpu command. The
// emulated memory gets `ret [d2,d3,a2,a3],28` there instead (the caller's call has made that frame); the image
// under test and the flashed base are unchanged.
export const stubCacheOp = (g) => g.__M.dbgWrite(0x608442e6, new Uint8Array([0xdf, 0xf0, 0x1c]));
const MOUNT = (g) => g.__M.dbgWrite(0x61e43b88, new Uint8Array([0, 0xf0, 0, 0]));
export default async function (g) {
  const late = Number(process.env.OM5_LATE_MOUNT ?? 0);
  if (process.env.OM5_UNMOUNTED !== '1' && !late) MOUNT(g);
  if (process.env.OM5_MARK === '1') {
    const b = Buffer.alloc(8); b.writeUInt32LE(0x54534e49, 0); b.writeUInt32LE(~0x54534e49 >>> 0, 4);
    g.__M.dbgWrite(0xa377ff00, new Uint8Array(b));
  }
  for (const poke of (process.env.OM5_POKE ?? '').split(',').filter(Boolean)) {
    const [a, hex] = poke.split(':');
    g.__M.dbgWrite(parseInt(a, 16), new Uint8Array(Buffer.from(hex, 'hex')));
  }
  const at = process.env.OM5_LDR_START, lab = g.__lab;
  if (at) {                                   // unset (the stock baseline): only the medium's timing as the case's
    stubCacheOp(g);
    const r = g.__call(parseInt(at, 16), {}, [0, 16]);
    const tid = r.d0 >>> 0;
    const t = lab.nk.tasks().get(tid);        // OM-Emu runs only the tasks its lab allows: allow ours
    if (t) lab.lt.allow.add(t[0]);
    console.log(`LOADER START called: task ${tid} entry ${t ? '0x' + (t[0] >>> 0).toString(16) : 'none'}`);
  }
  if (late) {
    g.__s.idle_slice(lab.lab_time() + late * 1e6);
    MOUNT(g);
    console.log(`LOADER medium mounted after ${late} ms`);
  }
}
