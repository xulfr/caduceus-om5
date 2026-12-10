// PRE and POST module for tools/dev/sess.mjs: core patch 0021's Live ND32 / ND64 mark (CADND). OM-Emu only: not a camera
// result. OM-Emu runs no Live ND, so PRE answers the shooting screen's reads of settings 1709..1711 (ND_STEP, default 4
// = ND16; ND_LV=0 for LV off), as the legacy tests/nd_shooting_labels.mjs did, and runs omkit/emu/pm_timer.mjs (OMKit's
// start). POST checks the drawn Live ND prefix (y 39, right-aligned to x 98): ND_WANT=16 the camera's own picture
// 0x2061, 32 / 64 core's (outside the stock pictures, 56 x 28); "-LV" at x 98 only with LV on.
//
//   S=card dir with OMKIT/CORE.BIN, OMKIT/MODULES/CADND.OMM, OMKIT.INI ([modules] CADND = on, [CADND] nd16 = 64)
//   ND_WANT=64 OMK_START=1 PRE=omkit/emu/nd_mark.mjs POST=omkit/emu/nd_mark.mjs OM_EMU_MODEL=E148 node tools/dev/sess.mjs \
//     OM_EMU IMG/omkit_0100.bin IMG/stock_0101.bin OUT 'wait:4000 poke:608442e6=dff01c wait:3000 ok wait:1000 s1 wait:1500' \
//     --ready --card=$S --loader=0x605af510,0,0
import assert from 'node:assert/strict';
import pmTimer from './pm_timer.mjs';

const IMG_TABLE = 0xa3435ccc, ND16 = 0x2061, LV = 0x2063;

export default async function (g) {
  const { __lab: lab, __M: M } = g;
  const step = Number(process.env.ND_STEP || 4), lv = process.env.ND_LV !== '0';
  if (!g.__ndMark) {
    g.__ndMark = 1;
    lab.hook_rt(0x60d5a294, (hle, r) => {
      if (r.d0 < 1709 || r.d0 > 1711) { hle.sim.packet('s'); return; }
      const v = Buffer.alloc(4);
      v.writeUInt32LE(r.d0 === 1710 ? step : r.d0 === 1711 ? Number(lv) : 1);
      M.dbgWrite(r.a0, v);
      hle.finish(r, { d0: 0 });
    }, 'inject-live-nd-display-settings');
    await pmTimer(g);
    return;
  }
  await pmTimer(g);
  const word = (a) => Buffer.from(M.dbgRead(a, 4)).readUInt32LE();
  const obj = word(IMG_TABLE + 4 * ND16), data = word(obj + 16), lvData = word(word(IMG_TABLE + 4 * LV) + 16);
  const w = Buffer.from(M.dbgRead(obj, 6));
  const want = Number(process.env.ND_WANT || 16);
  const draws = lab.draw_log.filter((d) => d.op === 'bitmap' && d.y === 39);
  const last = draws.filter((d) => d.x + d.width === 98).at(-1);
  assert.ok(last, 'a Live ND prefix right-aligned to x 98');
  assert.equal(last.data, data, 'the prefix is picture 0x2061 as the table gives it now');
  assert.equal(w.readUInt16LE(2), 56);
  assert.equal(w.readUInt16LE(4), 28);
  const stock = obj >= 0xa3200000 && obj < 0xa3300000;   // the camera's pictures (0x2061: 0xa324a710 on 1.1)
  assert.equal(stock, want === 16, want === 16 ? 'the camera\'s own ND16' : 'core\'s ND' + want + ' picture');
  assert.equal(draws.some((d) => d.data === lvData && d.x === 98), lv, '-LV only with LV on');
  console.log(`ND mark: ND${want} (picture 0x2061 -> ${obj.toString(16)}), LV ${lv ? 'on' : 'off'}: passed`);
}
