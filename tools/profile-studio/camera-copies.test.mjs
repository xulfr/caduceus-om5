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

import {recoverMonoCopies,makeMonoCopies,monoSize} from './camera-copies.mjs';
import {defaults} from './model.mjs';
// Unmodified MONOA.DAT / MONOB.DAT from test_studioflow.c: a copy saved, then favourited.
const monoSlots=()=>[
  {name:'MONOA.DAT',bytes:inflateRawSync(Buffer.from('Y2RgYGBiYGBwYGBgYGRgYPDNz8tXMDBkAAMWJkZmRoYhAQp3XdoAAA==','base64'))},
  {name:'MONOB.DAT',bytes:inflateRawSync(Buffer.from('Y2RgYGBkgAAQ7Zufl69gYAgRYGFiZIZJDnJQoqymDwA=','base64'))}
];
test('recovers the camera’s mono copy with its native settings',()=>{
  const slots=monoSlots();assert.equal(slots[0].bytes.length,monoSize);
  const result=recoverMonoCopies(slots);assert.equal(result.generation,2);
  const [r]=result.recipes;assert.equal(r.name,'Mono 01');assert.equal(r.base,'stock/monochrome');
  assert.deepEqual([r.adjustments.filter,r.adjustments.filterLevel,r.adjustments.toning,r.adjustments.filmGrain,r.adjustments.contrast],[4,2,1,3,1]);
  slots[0].bytes[20]^=1;const older=recoverMonoCopies(slots);assert.equal(older.generation,1);assert.equal(older.warnings.length,1);
});
test('a web mono library reproduces the camera’s copy bytes and refuses what the camera cannot hold',()=>{
  const [r]=recoverMonoCopies(monoSlots()).recipes, b=monoSlots()[1].bytes, bytes=makeMonoCopies([r]);
  assert.deepEqual([...bytes],[...b]);   // generation 1, no favourites: the camera's first save
  assert.throws(()=>makeMonoCopies([{...r,name:'Red Filter'}]),/unique/);
  assert.throws(()=>makeMonoCopies([{...r,adjustments:{...r.adjustments,sharpness:-4}}]),/sharpness/);
  assert.throws(()=>makeMonoCopies([{...r,base:'stock/natural',adjustments:defaults('stock/natural')}]),/monochrome/);
});
