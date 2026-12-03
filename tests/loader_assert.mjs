// POST module for tests/run_loader.py: read what the loader left. OM5_LOADER_EXPECT (JSON):
//   diag      the step loader.s stored in LD_DIAG (14 = installed and started)
//   entries   [[address, hex expected now]]: every table entry's bytes (new after an install, stock otherwise)
//   started   whether the test body's start ran (it writes 'STRT' at 0xa377ff10; init writes 'INIT' at +4)
//   inited    whether init ran
// The marker (0xa377ff00) must be clear at the end of every case.
export default async function (g) {
  const want = JSON.parse(process.env.OM5_LOADER_EXPECT);
  const rd = (a, n) => Buffer.from(g.__M.dbgRead(a, n));
  const diag = rd(0xa377ff08, 4).readUInt32LE(0);
  const mark = rd(0xa377ff00, 8).toString('hex');
  const tags = rd(0xa377ff10, 8).toString('latin1');
  const got = { diag, mark, started: tags.slice(0, 4) === 'STRT', inited: tags.slice(4) === 'INIT', entries: [] };
  const bad = [];
  for (const [a, hex] of want.entries ?? []) {
    const now = rd(a, hex.length / 2).toString('hex'), unc = rd(a + 0x40000000, hex.length / 2).toString('hex');
    got.entries.push([a, now]);
    if (now !== hex || unc !== hex) bad.push(`0x${a.toString(16)}: ${now} / ${unc}, expected ${hex}`);
  }
  if (diag !== want.diag) bad.push(`diag ${diag}, expected ${want.diag}`);
  if (mark !== '0000000000000000') bad.push(`install marker left set: ${mark}`);
  if ('started' in want && got.started !== want.started) bad.push(`start ran: ${got.started}, expected ${want.started}`);
  if ('inited' in want && got.inited !== want.inited) bad.push(`init ran: ${got.inited}, expected ${want.inited}`);
  console.log('LOADER ' + JSON.stringify({ ...got, entries: got.entries.length }));
  if (bad.length) throw new Error('loader: ' + bad.join('; '));
  console.log('ASSERTIONS passed');
}
