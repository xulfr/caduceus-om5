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
  r.adjustments.halation=2;assert.throws(()=>makeCameraCopies([r],bank),/halation/);
  r.adjustments.halation=0;assert.throws(()=>makeCameraCopies([{...r,name:'Base'}],bank),/unique/);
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
