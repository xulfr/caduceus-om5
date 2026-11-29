// POST module for tests/run_wb_row.py: print the settings the WB Compensation row touches, read through the
// firmware's own getter (0x602d000d, as tests/emulator_assert.mjs does). Emulator only.
export default function (g) {
  const G = (id) => g.__call(0x602d000d, { d0: id }, [0, 4]).d0 | 0;
  const out = { pm: G(111), mode: G(1578), ab: G(1580), gm: G(1593), tone: [976, 977, 978].map(G) };
  console.log('WBROW ' + JSON.stringify(out));
}
