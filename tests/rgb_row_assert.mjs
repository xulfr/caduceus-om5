// POST module (tests/run_rgb_row.py): the RGB curves row's cells after the keys. OM5_RGB_EXPECT = JSON
// {cells: {id: [5 offsets] | null (untagged)}, tone: {id: value}, row, ch, st: true (then tests/st_assert.mjs checks
// the delta tables, curves included)}. Emulator only.
import assert from 'node:assert/strict';
import stAssert from './st_assert.mjs';

export default function (g) {
  const M = g.__M;
  const want = JSON.parse(process.env.OM5_RGB_EXPECT || '{}');
  const h = Buffer.from(M.dbgRead(0x6218c2fe, 2)).readUInt16LE();
  assert.notEqual(h, 0, 'armed');
  const P = 0xa1e27d80 - 1 + h;
  const wc = id => g.__call(0x602f514d, { d0: id }, [0, 4]).d0 >>> 0;
  const G = id => g.__call(0x602d000d, { d0: id }, [0, 4]).d0 | 0;
  const pts = c => ((c >>> 24) & 255) !== 0xc5 ? null : [0, 1, 2, 3, 4].map(j => { const n = (c >>> (4 * j)) & 15; return n >= 8 ? n - 16 : n; });
  const ids = [985, 986, 987, 1030, 1031, 1032, 1002, 1006, 1010];
  // the focused list index, as rgb_ui.s rgb_row asks it: the panel's row list object (+4440), its method +4
  const rd = a => Buffer.from(M.dbgRead(a, 4)).readUInt32LE();
  const list = rd(rd(rd(0x61e588f4) + 4) + 4440);
  const focus = list ? g.__call(rd(rd(list) + 4), { a0: list }, [0, 0]).d0 & 0xffff : -1;
  const got = { cells: Object.fromEntries(ids.map(i => [i, pts(wc(i))])), tone: Object.fromEntries([976, 977, 978].map(i => [i, G(i)])),
    row: focus, ch: M.dbgRead(P + 1542, 1)[0], tm: M.dbgRead(P + 1178, 1)[0] };
  console.log('RGB ROW ' + JSON.stringify(got));
  for (const [id, v] of Object.entries(want.cells ?? {})) assert.deepEqual(got.cells[id], v, `cell ${id}`);
  // the Colour Mix row: six values per cell (1015 / 1050 / 1054) and P's matrix (tests/colour_mix.py)
  const six = c => ((c >>> 24) & 255) !== 0xc5 ? null : [0, 1, 2, 3, 4, 5].map(j => { const n = (c >>> (4 * j)) & 15; return n >= 8 ? n - 16 : n; });
  for (const [id, v] of Object.entries(want.mix ?? {})) assert.deepEqual(six(wc(Number(id))), v, `mix cell ${id}`);
  if (want.m) {
    const pb = Buffer.from(M.dbgRead(P + 1544, 20));
    assert.equal(pb.readInt16LE(0), 1, 'mix flag');
    assert.deepEqual([0, 1, 2].map(r => [0, 1, 2].map(c => pb.readInt16LE(2 + 6 * r + 2 * c))), want.m, 'mix matrix');
  }
  for (const [id, v] of Object.entries(want.tone ?? {})) assert.equal((got.tone[id] << 24) >> 24, v, `tone ${id}`);
  if (want.row !== undefined) assert.equal(got.row, want.row, 'focused row');
  if (want.ch !== undefined) assert.equal(got.ch, want.ch, 'channel');
  if (want.st) stAssert(g); else console.log('ASSERTIONS passed');
}
