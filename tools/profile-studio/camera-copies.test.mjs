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

import {makeCameraCopies} from './camera-copies.mjs';
import {cameraBank} from './camera-bank.mjs';
test('new library reproduces the C writer’s entire copy and carries extended values',()=>{
  const [slot]=slots(),[r]=recoverCopies([slot]).recipes;
  r.adjustments.shading=0; // CADCOLOR preserves this incoming byte but cannot apply it.
  slot.bytes[20+41]=0;
  const bank=cameraBank([{...r,name:'Base'}]);
  let bytes=makeCameraCopies([r],bank);
  assert.deepEqual([...bytes.subarray(20,118)],[...slot.bytes.subarray(20,118)]);
  Object.assign(r.adjustments,{mix:[4,-3,2,-1,0,7],sharpness:-5,blacks:-7,
    whites:3,tintHue:[2,4,11],tintStrength:[1,5,10],balance:-4,wbEnabled:0});
  bytes=makeCameraCopies([r],bank);
  assert.deepEqual(recoverCopies([{name:'STUDYB.DAT',bytes}]).recipes[0].adjustments,r.adjustments);
  r.adjustments.halation=2;assert.throws(()=>makeCameraCopies([r],bank),/halation/);
  r.adjustments.halation=0;assert.throws(()=>makeCameraCopies([{...r,name:'Base'}],bank),/unique/);
});
