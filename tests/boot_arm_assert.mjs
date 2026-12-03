// POST module for tests/run_boot_arm.py. OM5_BOOT_EXPECT = JSON {diag, armed, pend, films, count, slot0, block, table}:
//   diag   the card loader's last step (loader.s LD_DIAG 0xa377ff08: 14 done)
//   armed  the state block P is allocated; pend  P+16, the start-up refresh still pending (boot.s ST_PEND)
//   films  P+64 (films.s FL_STATE: 0 not tried, 1 loaded, 2 no / bad file); count  P+65
//   slot0  Color Profile 1's look index (from its name cells), or null for none
//   line_re  a regular expression the same line must match (the probe base's PROBE.TXT line)
//   probe  the probe base's words 0xa377ff20 (t0), +4 (t1), +8 (attempts left): {set: t0 and t1 non-zero, tries}
//   byte   [address, value]: the image byte at address (uncached) must be value
//   line   diag2t: the text init built at 0xa3690000 up to its CR LF (its DIAG2T.TXT line)
//   block  P+17 (boot.s CB_STATE: 0 not published, 1 published); table  P+20 non-zero (entry table published)
import assert from 'node:assert/strict';

export default function (g) {
  const want = JSON.parse(process.env.OM5_BOOT_EXPECT);
  const h = Buffer.from(g.__M.dbgRead(0x6218c2fe, 2)).readUInt16LE();
  const R = (id) => g.__call(0x602f50f8, { d0: id, d1: 1 }).d0 >>> 0;
  const got = { diag: Buffer.from(g.__M.dbgRead(0xa377ff08, 4)).readUInt32LE(), armed: h !== 0, pend: null, films: null, count: null, slot0: null, block: null, table: null };
  if (h) {
    const P = Buffer.from(g.__M.dbgRead(0xa1e27d80 - 1 + h, 80));
    got.pend = P[16]; got.films = P[64]; got.count = P[65]; got.block = P[17]; got.table = P.readUInt32LE(20) !== 0;
    const tag = R(916);
    got.slot0 = (tag >>> 16) === 0x464c ? (tag >>> 8) & 255 : null;
  }
  if ('line' in want || 'line_re' in want) {
    const b = Buffer.from(g.__M.dbgRead(0xa3690000, 64)).toString('latin1');
    got.line = b.slice(0, b.indexOf('\r\n'));
  }
  if ('probe' in want) {
    const w = Buffer.from(g.__M.dbgRead(0xa377ff20, 12));
    got.probe = { set: w.readUInt32LE(0) !== 0 && w.readUInt32LE(4) !== 0, tries: w.readUInt32LE(8) };
  }
  if ('byte' in want) got.byte = [want.byte[0], Buffer.from(g.__M.dbgRead(want.byte[0] + 0x40000000, 1))[0]];
  const re = want.line_re;
  delete want.line_re;
  console.log('BOOT ARM ' + JSON.stringify(got));
  if (re) assert.match(got.line, new RegExp(re), 'line_re');
  for (const k of Object.keys(want)) assert.deepEqual(got[k], want[k], k);
  console.log('ASSERTIONS passed');
}
