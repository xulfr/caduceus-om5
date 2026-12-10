import test from 'node:test';
import assert from 'node:assert/strict';
import {Library,defaults,natural,catalog,decodeCard,parseImport} from './model.mjs';
async function fixture(){
  const files=new Map(), storage={getItem:k=>files.get(k)??null,setItem:(k,v)=>files.set(k,v)};
  const lib=new Library(storage);await lib.mount('A');
  const r={version:1,id:'recipe/one',name:'One',base:natural,adjustments:defaults(natural)};
  return {files,storage,lib,r};
}
test('two cards and stock-only recovery preserve identities',async()=>{
  const {files,lib,r}=await fixture();
  for(let i=0;i<8;i++)await lib.save({...r,id:'recipe/'+i});
  await lib.favourite('recipe/4');lib.apply('recipe/4');await lib.mount('B');
  assert.equal(lib.active,natural);assert.equal(lib.entries.length,catalog.length);
  await lib.mount('A');assert.deepEqual(lib.data.favourites,['recipe/4']);assert.equal(lib.data.recipes.length,8);
  await lib.mount(null);await assert.rejects(()=>lib.save(r));assert.equal(lib.entries.length,catalog.length);
  files.set('profile-studio/A','bad');await lib.mount('A');assert.ok(lib.error);lib.apply('art/instant-film');assert.equal(lib.active,'art/instant-film');await assert.rejects(()=>lib.save(r));assert.equal(files.get('profile-studio/A'),'bad');
});
test('strict interchange and base capabilities; duplicate import preserves original',async()=>{
  const {r,lib}=await fixture();r.adjustments.wb=[-2,4];const dto=parseImport(JSON.stringify(r));await lib.save(dto);
  dto.adjustments.wb[0]=7;assert.equal(lib.lookup(r.id).adjustments.wb[0],-2);
  await assert.rejects(()=>lib.save(dto));await lib.save(dto,true);assert.equal(lib.lookup(r.id).adjustments.wb[0],7);
  for(const bad of [{...r,base:'art/instant-film'},{...r,version:2},{...r,id:'stock/natural'},{...r,name:''},{...r,adjustments:{...r.adjustments,wb:[8,0]}}])assert.throws(()=>parseImport(JSON.stringify(bad)));
  assert.throws(()=>decodeCard('null'));assert.throws(()=>parseImport(' '.repeat(16385)));
});
test('failed and stale writes retain working library and card bytes',async()=>{
  const {files,storage,lib,r}=await fixture();await lib.save(r);const original=files.get('profile-studio/A');
  storage.setItem=()=>{throw Error('full')};await assert.rejects(()=>lib.favourite(r.id));assert.equal(files.get('profile-studio/A'),original);assert.deepEqual(lib.data.favourites,[]);
  files.set('profile-studio/A',original+' ');await assert.rejects(()=>lib.save({...r,name:'Two'},true),/remount/i);
  assert.equal(lib.lookup(r.id).name,'One');
});

test('deleting a card recipe also retires its favourite',async()=>{
  const {lib,r}=await fixture();await lib.save(r);await lib.favourite(r.id);
  await assert.rejects(()=>lib.remove(natural));await lib.remove(r.id);
  assert.equal(lib.lookup(r.id),undefined);assert.deepEqual(lib.data.favourites,[]);
});

test('card removal returns to the last stock mode even after custom application',async()=>{
  const {lib,r}=await fixture();lib.apply('art/instant-film');await lib.save(r);lib.apply(r.id);
  await lib.mount(null);assert.equal(lib.active,'art/instant-film');
});

import {cameraBank} from './camera-bank.mjs';
import {createRequire} from 'node:module';
const {looksBin}=createRequire(import.meta.url)('../../looklab/app.js');
test('camera export matches the LookLab wire format and rejects unsupported recipes',async()=>{
  const {r}=await fixture();
  Object.assign(r.adjustments,{wb:[-2,5],contrast:-2,highlights:7,shadows:-7});
  r.adjustments.hue[3]=-6;r.adjustments.light[11]=4;r.adjustments.sat[1]=5;
  assert.deepEqual(cameraBank([r]),looksBin([{...r.adjustments,name:r.name}]));
  assert.throws(()=>cameraBank([r,r]),/unique/);
  assert.throws(()=>cameraBank([{...r,name:'Long camera name'}]),/ASCII/);
  assert.throws(()=>cameraBank([{...r,base:'stock/vivid',adjustments:{}}]),/base/);
  assert.throws(()=>cameraBank(Array(11).fill(r)),/1–10/);
});
