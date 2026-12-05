import test from 'node:test';
import assert from 'node:assert/strict';
import {inflateRawSync} from 'node:zlib';
import {recoverCopies} from './camera-copies.mjs';

// Unmodified outputs of test_studioflow.c, captured via STUDIO_FRAME_DIR.
const slots=()=>[
  {name:'STUDYA.DAT',bytes:inflateRawSync(Buffer.from('Y2RgYGBiYGBIbPxgzsjAwADGTMz///1lYf3zm+0X43+mf8x/Wf6w/mb/+Y+JmYX1/7+/f34zMDIy//vPyMT8709wSWlKpYKBIQMDHp0MqICRYRSMgiEDHu+srQYA','base64'))},
  {name:'STUDYB.DAT',bytes:inflateRawSync(Buffer.from('Y2RgYGBkYGBIbPxgDqJHwSgYBajgxcz0NwA=','base64'))}
];
test('reads both camera-written generations and recovers the named draft',()=>{
  const result=recoverCopies(slots().reverse());assert.equal(result.generation,2);
  const [r]=result.recipes;assert.equal(r.name,'Study 01');assert.equal(r.adjustments.sat[0],-2);
  assert.deepEqual(r.adjustments.wb,[3,-2]);assert.deepEqual(r.adjustments.hue.slice(0,3),[1,2,3]);
});
test('damaged newer slot falls back, two damaged slots refuse recovery',()=>{
  const files=slots();files[0].bytes[36]^=1;
  const recovered=recoverCopies(files);assert.equal(recovered.generation,1);assert.equal(recovered.warnings.length,1);
  files[1].bytes=files[1].bytes.subarray(0,44);assert.throws(()=>recoverCopies(files),/checksum/);
  assert.throws(()=>recoverCopies([files[0],files[0]]),/once/);
});
