// POST module (tests/run_sharpness.py): OM5_SHARP_EXPECT = JSON {id: value (signed), key: value of key 0x8119}.
import assert from 'node:assert/strict';
export default function (g) {
  const want = JSON.parse(process.env.OM5_SHARP_EXPECT || '{}');
  const G = id => (g.__call(0x602d000d, { d0: id }, [0, 4]).d0 << 24) >> 24;
  const K = key => (g.__call(0x6005faa9, { d0: key, d1: 0, a0: 0 }, [0xc0, 12]).d0 << 24) >> 24;
  const got = { 904: G(904), 905: G(905), 7: G(7), key: K(0x8119) };
  console.log('SHARP ' + JSON.stringify(got));
  for (const [k, v] of Object.entries(want)) assert.equal(got[k], v, k);
  console.log('ASSERTIONS passed');
}
