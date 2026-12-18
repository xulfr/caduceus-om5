// PRE and POST module for tools/dev/sess.mjs (omkit/emu/run_pmto.py). OM-Emu only: not a camera result.
// PRE: mounts the card; with OMK_START=1 it also does what OM-Emu leaves out for OMKit's loader (OMK_LOAD waits for the
// section submission word 0xa26e2698 = 0x3ff, which OM-Emu never sets) and puts back the 8 stock bytes of the data cache
// drop 0x608442e6 that sess.mjs --loader stubs (OMKit's core checks them in its firmware fingerprint, drv.c). The loader
// task, already started by --loader, then reads OMKIT\CORE.BIN during the first keys. OMK_TAMPER=ADDR writes another
// time (12345 ms) at one timer place first, as another patch would. Then it records every arm of the direct-setting
// screen's inactivity timer (0x60f10fd2, d0 = event 500) with its time (d1, ms).
// POST: prints the arms and C:\OMKIT\LOG\CORE.LOG; OMK_EXPECT_MS asserts the time of every arm; OMK_READ_CELLS=ID,..
// prints those settings as the firmware's raw reader gives them (gID: its getter).
const arms = [], traced = [];
export default async function (g) {
  const M = g.__M, s = g.__s;
  if (g.__pmTimer) {
    const ms = [...new Set(arms.map((a) => a.ms))];
    console.log(`PM_TIMER arms=${arms.length} ms=${JSON.stringify(ms)}`);
    if (process.env.OMK_TRACE_PC) console.log('TRACE ' + JSON.stringify(traced));
    const sites = [0x60e3c4f8, 0x60e3c567, 0x60e3c5ea, 0x60e3c6df, 0x60e3c7db, 0x60e3c8de, 0x60e3c9d6, 0x60e3ca98, 0x60e3daca];
    console.log('PM_SITES ' + sites.map((a) => Buffer.from(M.dbgRead(a + 0x40000000 + 1, 2)).readInt16LE()).join(' '));
    try {   // the firmware's own fopen / fread / fclose, with the frames OMKit's thunks.s uses for them
      const lab = s.lab, call = (fn, regs, frame) => g.__call(fn, regs, frame);   // sess.mjs: lab.call, 400000 steps
      const path = lab.alloc(Buffer.from('C:\\OMKIT\\LOG\\CORE.LOG\0', 'latin1'), 4), mode = lab.alloc(Buffer.from('r\0'), 4);
      const fp = call(0x606aa3bd, { a0: path, a1: mode }, [0x00, 4]).a0 >>> 0;
      if (fp) {
        const buf = lab.alloc(new Uint8Array(65536), 64);
        const n = call(0x606aa54e, { a0: buf, d0: 1, d1: 65536, a1: fp }, [0xf0, 24]).d0 >>> 0;
        call(0x606aa3c6, { a0: fp }, [0xb0, 16]);
        console.log('CORE.LOG ' + n + ' bytes:\n' + Buffer.from(M.dbgRead(buf, n)).toString('latin1').replace(/\r/g, '').replace(/^/gm, '| '));
      } else console.log('CORE.LOG: none');
    } catch (e) { console.log('CORE.LOG: not read (' + e.message + ')'); }
    if (process.env.OMK_DUMP) {   // ADDR:LEN:FILE - guest memory to a host file (for OMKit's tools/hookcheck.py; local only,
      const [a, n, f] = process.env.OMK_DUMP.split(':');   // never committed: it is firmware)
      const fs = await import('node:fs');
      const len = Number(n), out = Buffer.alloc(len);
      for (let o = 0; o < len; o += 0x10000) Buffer.from(M.dbgRead(Number(a) + o, Math.min(0x10000, len - o))).copy(out, o);
      fs.writeFileSync(f, out);
      console.log(`DUMP ${a} ${len} bytes -> ${f}`);
    }
    if (process.env.OMK_READ_CELLS) {   // settings read back through the firmware's raw reader (OMKit's drv_setting_read)
      // an id written gNNN is read through the firmware's getter 0x602d000d instead (OMKit's drv_setting_get, prof_read):
      // the WB shifts 1580..1605 read 0 through the raw reader
      const items = process.env.OMK_READ_CELLS.split(',');
      const ids = items.map((t) => Number(t.replace(/^g/, '')));
      const vals = items.map((t, i) => g.__call(t[0] === 'g' ? 0x602d000d : 0x602f4c5b, { d0: ids[i] }, [0x00, 4]).d0 | 0);
      console.log('CELLS ' + ids.map((id, i) => `${id}=${vals[i]}`).join(' '));
    }
    const want = process.env.OMK_EXPECT_MS === undefined ? null : Number(process.env.OMK_EXPECT_MS);
    if (want !== null) {
      if (!arms.length) throw new Error('the picture mode timer was never armed');
      // OMK_TOUCH_MS: the screen's timer during a whole-screen visit also arms the touch poll (CADDRV, 40 ms)
      const also = process.env.OMK_TOUCH_MS ? Number(process.env.OMK_TOUCH_MS) : null;
      const other = ms.filter((v) => v !== want && v !== also);
      if (!ms.includes(want) || other.length) throw new Error(`timer armed with ${JSON.stringify(ms)} ms, expected ${want}`);
    }
    console.log('ASSERTIONS passed');
    return;
  }
  g.__pmTimer = true;
  M.dbgWrite(0x61e43b88, new Uint8Array([0, 0xf0, 0, 0]));
  // The data cache routines' drain of the CPU's bus buffer (0x6084417a: read, set and wait on 0x98100000 + 0x400 * CPU,
  // a register OM-Emu does not model) skipped to its end with a bra: the write-back-and-drop 0x60844232 that the
  // broker's word_set calls (core's drv_code_word) then returns as it does on the camera. Outside core's fingerprint
  M.dbgWrite(0x6084417a, new Uint8Array([0xca, 0x77]));
  if (process.env.OMK_TAMPER) {
    const a = parseInt(process.env.OMK_TAMPER, 16);
    M.dbgWrite(a + 1, new Uint8Array([12345 & 0xff, 12345 >> 8]));
  }
  if (process.env.OMK_START === '1') {
    M.dbgWrite(0x608442e6, new Uint8Array([0xf1, 0xe7, 0xf1, 0xe2, 0x3c, 0x20, 0x08, 0x43]));
    M.dbgWrite(0xa26e2698, new Uint8Array([0xff, 0x03, 0, 0]));
    // OM-Emu starts only the tasks its lab knows: also those whose entry is in core's image (0x6345a010.., cached view)
    const allow = g.__lab.lt.allow, has = allow.has.bind(allow);
    allow.has = (e) => (e >= 0x6345a000 && e < 0x63780000) || has(e);
  }
  const tracePc = process.env.OMK_TRACE_PC ? parseInt(process.env.OMK_TRACE_PC, 16) : -1;
  M.setExecTrace((pc) => {
    if (pc === tracePc) {     // OMK_TRACE_PC=ADDR: d0, d1 at each entry (for example core's drv_ui_write_fix: id, value)
      const r = M.getRegs();
      traced.push([r[0] >>> 0, r[1] | 0]);
      return;
    }
    if (pc !== 0x60f10fd2) return;
    const r = M.getRegs();
    if ((r[0] >>> 0) === 500) arms.push({ ms: r[1] | 0 });
  });
}
