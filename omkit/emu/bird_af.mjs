// PRE and POST module for tools/dev/sess.mjs (omkit/emu/run_bird.py): pm_timer.mjs's start of OMKit, then CADBIRD's two
// hooks driven through the firmware's own functions. OM-Emu runs no autofocus, so POST sets by hand what the focus task
// would have: the C-AF state, the tracking state and the part chosen. OM-Emu only: not a camera result.
import timer from './pm_timer.mjs';
const POINT = 0xa2751110, TRACK_SLOT = 0xa2750f74, BODY_SLOT = 0xa2751008, BYTES = 0x34;
const GATE = 0x6071ff46, FRAME = 0x60723547, STATE = 0x6215e55c, TRACK_PTR = 0xa2766058, PART = 0x6215a690 + 0x2b0;
const STOCK_SETTER = 0x606d9823;        // C-AF+TR's: the model for CADBIRD's
export default async function (g) {
  if (!g.__pmTimer) return timer(g);
  const M = g.__M, lab = g.__s.lab, on = process.env.BIRD === '1';
  const w32 = (a, v) => { const b = Buffer.alloc(4); b.writeUInt32LE(v >>> 0); M.dbgWrite(a, b); };
  const rd = (a, n) => Buffer.from(M.dbgRead(a, n));
  const fails = [], check = (what, ok) => { console.log(`BIRD ${ok ? 'ok' : 'FAILED'}: ${what}`); if (!ok) fails.push(what); };
  const gate = () => g.__call(GATE, {}, [0, 4]).d0 & 0xff;
  const frame = () => g.__call(FRAME, {}, [0, 24]);
  const track = lab.alloc(new Uint8Array(128), 16) >>> 0, uncached = (track | 0x20000000) >>> 0;
  const mode = (v) => { w32(TRACK_PTR, uncached); M.dbgWrite(uncached + 84, new Uint8Array([v])); };
  w32(STATE, 2); w32(STATE + 0x40000000, 2);
  mode(1);
  check(on ? 'C-AF+TR: the gate opens' : 'C-AF+TR: the gate stays shut', gate() === (on ? 1 : 0));
  mode(2);
  M.dbgWrite(POINT, new Uint8Array(BYTES));
  M.dbgWrite(PART, new Uint8Array([0])); M.dbgWrite(PART + 0x40000000, new Uint8Array([0]));
  const open = gate();
  check(on ? 'plain C-AF: the gate opens' : 'off or stock: the gate stays shut', open === (on ? 1 : 0));
  frame();
  const ours = rd(POINT, BYTES), slot = rd(BODY_SLOT, 24);
  console.log(`BIRD slot ${slot.toString('hex')}\nBIRD point ${ours.toString('hex')}`);
  if (on) {
    check('the point is a body at 480,240 of 640x480', ours[0] === 10 && ours.readUInt32LE(0x10) === 480 && ours.readUInt32LE(0x14) === 240 && ours.readUInt32LE(8) === 640);
    // A C-AF that began without a subject has no part chosen (255): the frame function takes the body all the same
    M.dbgWrite(POINT, new Uint8Array(BYTES));
    M.dbgWrite(PART, new Uint8Array([255])); M.dbgWrite(PART + 0x40000000, new Uint8Array([255]));
    gate();
    frame();
    check('a subject that came late: the same point', rd(POINT, BYTES).equals(ours));
    // The firmware's tracking setter, given the same target: the same 0x34 bytes but the kind
    M.dbgWrite(TRACK_SLOT, slot);
    M.dbgWrite(POINT, new Uint8Array(BYTES));
    g.__call(STOCK_SETTER, {}, JSON.parse(process.env.BIRD_FRAME));
    const theirs = rd(POINT, BYTES);
    console.log(`BIRD stock ${theirs.toString('hex')}`);
    const diff = [...ours.keys()].filter((i) => ours[i] !== theirs[i]);
    check(`only the kind differs from the stock tracking setter's block (bytes ${diff})`, diff.length === 1 && diff[0] === 0 && theirs[0] === 4);
  } else check('the frame function leaves the point alone', ours.every((b) => b === 0));
  await timer(g);
  if (fails.length) throw new Error(`CADBIRD: ${fails.length} failed`);
}
