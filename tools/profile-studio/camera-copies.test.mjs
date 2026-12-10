import test from 'node:test';
import assert from 'node:assert/strict';
import {inflateRawSync} from 'node:zlib';
import {recoverCopies} from './camera-copies.mjs';

import {makeCameraCopies} from './camera-copies.mjs';
import {cameraBank} from './camera-bank.mjs';
// Unmodified STUDY2A.DAT / STUDY2B.DAT from test_studioflow.c: generation 1 empty, generation 2
// with the copy Portra 01.
const v2=()=>[
  {name:'STUDY2A.DAT',bytes:inflateRawSync(Buffer.from('dcuxDcJADEDRb/uOjJGMABU1ggFQNkgWiBSxAA0FIzAlLdydjSgp+M2r/vFwGpUBBabrcy9ACHy9AzOCqIW3lGvZvCXUraWaS/dytZTDWy2ImIeoeT0v62Wdhu0O+Hvym/SP5fYB','base64'))},
  {name:'STUDY2B.DAT',bytes:inflateRawSync(Buffer.from('c3Z0CWJiUGBgZGBgSGz8YM7AwMDwn5EBzFdhYGD4d2ifNAA=','base64'))}
];
test('reads the camera’s archive: the newest generation; a damaged one falls back, two refuse',()=>{
  const result=recoverCopies(v2().reverse());assert.equal(result.generation,2);assert.equal(result.home,-1);
  const [r]=result.recipes;assert.equal(r.name,'Portra 01');assert.deepEqual(r.adjustments.wb,[3,-2]);
  assert.deepEqual(r.adjustments.hue.slice(0,3),[1,2,3]);
  const damaged=v2();damaged[0].bytes[40]^=1;
  const older=recoverCopies(damaged);assert.equal(older.generation,1);assert.equal(older.recipes.length,0);
  assert.match(older.warnings[0],/checksum/);
  damaged[1].bytes=damaged[1].bytes.subarray(0,30);assert.throws(()=>recoverCopies(damaged),/checksum/);
  assert.throws(()=>recoverCopies([v2()[0],v2()[0]]),/once/);
  assert.throws(()=>recoverCopies([{name:'STUDYA.DAT',bytes:v2()[0].bytes}]),/Select/);
});
test('a new library reproduces the C writer’s copy record; extended values round-trip',()=>{
  const [r]=recoverCopies(v2()).recipes,c=v2()[0].bytes;
  r.adjustments.shading=0;c[32+4+41]=0;   // CADCOLOR preserves this incoming byte but cannot apply it
  const bank=cameraBank([{...r,name:'Base'}]);
  let bytes=makeCameraCopies([r],bank);
  assert.deepEqual([...bytes.subarray(32,32+4+98)],[...c.subarray(32,32+4+98)]);   // length, kind, flags, payload
  assert.equal(String.fromCharCode(...bytes.subarray(0,4)),'CADR');
  Object.assign(r.adjustments,{mix:[4,-3,2,-1,0,7],sharpness:-5,blacks:-7,
    whites:3,tintHue:[2,4,11],tintStrength:[1,5,10],balance:-4,wbEnabled:0});
  bytes=makeCameraCopies([r],bank);
  assert.deepEqual(recoverCopies([{name:'STUDY2B.DAT',bytes}]).recipes[0].adjustments,r.adjustments);
  const many=Array.from({length:100},(_,i)=>({...r,id:'recipe/m'+i,name:'Study '+String(i+1).padStart(2,'0')}));
  assert.equal(recoverCopies([{name:'STUDY2B.DAT',bytes:makeCameraCopies(many,bank)}]).recipes.length,100);
  assert.throws(()=>makeCameraCopies([...many,{...r,id:'recipe/x',name:'Study 101'}],bank),/1–100/);
  assert.equal(bytes[4],2);                // no format v2 field: version 2, as older modules read
  r.adjustments.grain=4;assert.throws(()=>makeCameraCopies([r],bank),/grain/);
  r.adjustments.grain=0;assert.throws(()=>makeCameraCopies([{...r,name:'Base'}],bank),/unique/);
});
const c3='c3Z0CWJmUGAQYmBgSGz8YM4OpBkZgRhI/2FiYEgCshiZmP//+8vC+uc32y/G/0z/mP+y/GH9zf7zHxMzCytQ5s9voBbmf/+B6v79CcgvKilKVDAwZACZhEMnAypgTAIZgEMtIz5bTEDamYm3BaeL8NpiRqJfyLPFnNQQI8sWC7r4xYgUWwrAqY0E4JdaDk1gJAAmBi4GJg5mBub/QCbD/zTLvwA=';
test('recipe format v2: halation, glow and the WB mode round-trip (version 3) and read the C writer’s',()=>{
  const [r]=recoverCopies(v2()).recipes,bank=cameraBank([{...r,name:'Base',adjustments:{...r.adjustments,shading:0}}]);
  r.adjustments.shading=0;
  Object.assign(r.adjustments,{halation:3,halationRadius:-1,halationThreshold:2,bloom:5,bloomRadius:2,
    bloomThreshold:-2,wbMode:5,wbKelvin:-12});
  const bytes=makeCameraCopies([r],bank);
  assert.equal(bytes[4],3);
  assert.deepEqual(recoverCopies([{name:'STUDY2B.DAT',bytes}]).recipes[0].adjustments,r.adjustments);
  // STUDY2V3.DAT from test_studioflow.c (generation 18, slot A): "New 01" saved with halation 3 (radius -1), glow 2, WB Shade
  const c=inflateRawSync(Buffer.from(c3,'base64'));
  assert.equal(c[4],3);
  const back=recoverCopies([{name:'STUDY2A.DAT',bytes:c}]).recipes;
  const fresh=back.find(x=>x.name==='New 01').adjustments;
  assert.deepEqual([fresh.halation,fresh.halationRadius,fresh.bloom,fresh.bloomRadius,fresh.wbMode],[3,-1,2,0,3]);
  assert.ok(back.filter(x=>x.name!=='New 01').every(x=>!x.adjustments.halation&&!x.adjustments.wbMode));
});
test('the freeform tone curve: tag 3 round-trips (version 4), a bad curve is refused',()=>{
  const [r]=recoverCopies(v2()).recipes,bank=cameraBank([{...r,name:'Base',adjustments:{...r.adjustments,shading:0}}]);
  r.adjustments.shading=0;r.adjustments.curve=[0,12,128,150,255,240];
  let bytes=makeCameraCopies([r],bank);
  assert.equal(bytes[4],4);
  assert.deepEqual([...bytes.subarray(32+4+98,32+4+98+6)],[3,0,9,0,1,0]);
  assert.deepEqual(recoverCopies([{name:'STUDY2B.DAT',bytes}]).recipes[0].adjustments,r.adjustments);
  r.adjustments.halation=2;
  bytes=makeCameraCopies([r],bank);
  assert.equal(bytes[4],4);
  assert.deepEqual(recoverCopies([{name:'STUDY2B.DAT',bytes}]).recipes[0].adjustments,r.adjustments);
  assert.throws(()=>makeCameraCopies([{...r,adjustments:{...r.adjustments,curve:[9,0,9,9]}}],bank),/curve/);
  delete r.adjustments.curve;
  assert.equal(makeCameraCopies([r],bank)[4],3);
});

import {recoverMonoCopies,makeMonoCopies} from './camera-copies.mjs';
import {defaults} from './model.mjs';
// Unmodified MONO2A.DAT / MONO2B.DAT from test_studioflow.c: the camera's first save (generation 1), then favourited.
const mono2=()=>[
  {name:'MONO2A.DAT',bytes:inflateRawSync(Buffer.from('c3Z0CWJiUGBgYoAARgYGhv9Qjj0DA4M4AxOjb35evoKBIUSQhYmRmRHMcuDqegoA','base64'))},
  {name:'MONO2B.DAT',bytes:inflateRawSync(Buffer.from('c3Z0CWJiUGBgZIAAEP2fCcK2Z2BgEGdgYvDNz8tXMDCECLIwMTJDFE+unfsQAA==','base64'))}
];
test('a web mono library is the camera’s own first save, byte for byte, and refuses what the camera cannot hold',()=>{
  const result=recoverMonoCopies(mono2());assert.equal(result.generation,2);
  const [r]=result.recipes;assert.equal(r.name,'Mono 01');
  assert.deepEqual([r.adjustments.filter,r.adjustments.filterLevel,r.adjustments.toning,r.adjustments.filmGrain,r.adjustments.contrast],[4,2,1,3,1]);
  assert.deepEqual([...makeMonoCopies([r])],[...mono2()[1].bytes]);   // generation 1, no favourite, no home
  assert.throws(()=>makeMonoCopies([{...r,name:'Red Filter'}]),/unique/);
  assert.throws(()=>makeMonoCopies([{...r,adjustments:{...r.adjustments,sharpness:-4}}]),/sharpness/);
  assert.throws(()=>makeMonoCopies([{...r,base:'stock/natural',adjustments:defaults('stock/natural')}]),/monochrome/);
  const damaged=mono2();damaged[0].bytes[40]^=1;
  const older=recoverMonoCopies(damaged);assert.equal(older.generation,1);assert.equal(older.warnings.length,1);
});
