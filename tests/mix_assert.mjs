// POST module (tests/run_colour_mix.py): Color Mix. OM5_MIX_EXPECT = JSON {m: 3x3 | null (flag clear), apply: address
// of hsl.s mix_apply, hook: true}. Checks P's flag and M (the model in tests/colour_mix.py), then runs mix_apply on a
// made-up job (ctx+12 = S, S+80 a camera-like matrix) and compares S+80 with OM's own multiply 0x603e4cad and row
// normalisation 0x603e4f0c run on the same inputs; every row must sum to 128. Emulator only.
import assert from 'node:assert/strict';

export default function (g) {
  const M = g.__M;
  const want = JSON.parse(process.env.OM5_MIX_EXPECT || '{}');
  const h = Buffer.from(M.dbgRead(0x6218c2fe, 2)).readUInt16LE();
  if (want.unarmed) {              // no card file: stock + base (the card-only loader); nothing of Caduceus runs
    assert.equal(h, 0, 'not armed');
    assert.notEqual(Buffer.from(M.dbgRead(0x603e8ff3, 1))[0], 0xdc, 'no hook at the matrix build call');
    console.log('MIX ' + JSON.stringify({ armed: false }));
    console.log('ASSERTIONS passed');
    return;
  }
  assert.notEqual(h, 0, 'armed');
  const P = 0xa1e27d80 - 1 + h;
  const pb = Buffer.from(M.dbgRead(P + 1544, 20));
  const flag = pb.readInt16LE(0), m = [0, 1, 2].map(r => [0, 1, 2].map(c => pb.readInt16LE(2 + 6 * r + 2 * c)));
  console.log('MIX ' + JSON.stringify({ flag, m }));
  if (want.hook) assert.equal(Buffer.from(M.dbgRead(0x603e8ff3, 1))[0], 0xdc, 'jmp at the matrix build call');
  if (want.m === null) { assert.equal(flag, 0, 'no mix'); }
  else { assert.equal(flag, 1, 'mix flag'); assert.deepEqual(m, want.m, 'M'); }
  if (!want.apply) { console.log('ASSERTIONS passed'); return; }
  const alloc = n => g.__call(0x60023818, { d0: n }, [0, 4]).a0 >>> 0;
  const ctx = alloc(64), S = alloc(256), A = alloc(32), B = alloc(32), Mm = alloc(32);
  const cam = [[180, -40, -12], [-30, 170, -12], [6, -60, 182]];   // rows sum to 128, as S+80
  const put = (a, mat) => { const b = Buffer.alloc(18); mat.flat().forEach((v, i) => b.writeInt16LE(v, 2 * i)); M.dbgWrite(a, new Uint8Array(b)); };
  const get = a => { const b = Buffer.from(M.dbgRead(a, 18)); return [0, 1, 2].map(r => [0, 1, 2].map(c => b.readInt16LE(6 * r + 2 * c))); };
  const ctxb = Buffer.alloc(64); ctxb.writeUInt32LE(S, 12); M.dbgWrite(ctx, new Uint8Array(ctxb));
  put(S + 80, cam);
  g.__call(Number(want.apply), { a0: ctx }, [0xf0, 40]);
  const got = get(S + 80);
  let exp = cam;
  if (flag === 1) {
    put(Mm, m); put(B, cam);
    g.__call(0x603e4cad, { a0: A, a1: Mm, d0: B }, [0xf0, 116]);
    g.__call(0x603e4f0c, { a0: B, a1: A }, [0xb0, 12]);
    exp = get(B);
  }
  console.log('MIX S+80 ' + JSON.stringify(got));
  assert.deepEqual(got, exp, 'S+80 as OM multiply and normalisation give it');
  for (const r of got) assert.equal(r[0] + r[1] + r[2], 128, 'rows sum to 128');
  console.log('ASSERTIONS passed');
}
