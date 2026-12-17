import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {mixValue,mixTint,mixEffect,mixWb,mixBase,mixAdjustments,mixRecipes,rcEval,rcMix,rcCheck,rcLin,mixMono} from './mix.mjs';
import {defaults,natural,monochrome,kelvin,kelvinStep} from './model.mjs';
// The camera's vectors (C, recipemix.c), parsed from the shared header
const header=readFileSync(new URL('../../omkit/modules/cadcolor/tests/mix_vectors.h',import.meta.url),'utf8');
const rows=name=>header.split(name)[1].split('};')[0].match(/\{[-\d, ]+\}/g).map(r=>r.slice(1,-1).split(',').map(Number));
test('the camera vectors',()=>{
  const v=rows('mix_value_vectors'),t=rows('mix_tint_vectors');
  assert.ok(v.length>=15&&t.length>=8);
  for(const [a,b,w,lo,hi,want] of v)assert.equal(mixValue(a,b,w,lo,hi),want,`${a} ${b} ${w}`);
  for(const [ca,sa,cb,sb,w,c,s] of t)assert.deepEqual(mixTint(ca,sa,cb,sb,w),[c,s],`${ca} ${cb} ${w}`);
  const e=rows('mix_effect_vectors'),b=rows('mix_wb_vectors');
  assert.ok(e.length>=8&&b.length>=8);
  for(const v of e)assert.deepEqual(mixEffect(v.slice(0,3),v.slice(3,6),v[6]),v.slice(7),v.join(' '));
  for(const [ma,ka,mb,kb,w,m,k] of b){
    const [mode,step]=mixWb(ma,kelvinStep(ka),mb,kelvinStep(kb),w);
    assert.deepEqual([mode,kelvin(step)],[m,k],`${ma} ${mb} ${w}`);
  }
});
test('the camera base: the camera vectors (R5-25)',()=>{
  const v=rows('mix_base_vectors');
  assert.ok(v.length>=8);
  for(const r of v)assert.deepEqual(mixBase(r.slice(0,3),r.slice(3,6),r[6]),r.slice(7),r.join(' '));
  const A={...defaults(natural),base:1},B={...defaults(natural)};
  const m=mixAdjustments(A,B,30);
  assert.deepEqual([m.base,m.base2,m.baseMix],[1,0,3]);
});
test('monochrome recipes: the camera vectors, and two mono recipes mixed',()=>{
  const m=rows('mix_mono_vectors');
  assert.ok(m.length>=6);
  for(const v of m)assert.deepEqual(mixMono(v.slice(0,10),v.slice(10,20),v[20]),v.slice(21),v.join(' '));
  const A={version:1,id:'recipe/a',name:'A',base:monochrome,adjustments:{...defaults(monochrome),filter:3,filterLevel:2,contrast:1}};
  const B={version:1,id:'recipe/b',name:'B',base:monochrome,adjustments:{...defaults(monochrome),filter:6,filterLevel:3,contrast:-2}};
  const r=mixRecipes(A,B,30,{id:'recipe/m',name:'M'});
  assert.deepEqual([r.base,r.adjustments.filter,r.adjustments.filterLevel,r.adjustments.contrast],[monochrome,3,2,0]);
});
test('effects and WB in a mix: on as the larger share, a temperature blended between two modes',()=>{
  const A={...defaults(natural),halation:4,halationRadius:1,wbMode:2},B={...defaults(natural),bloom:3,wbMode:3};
  const m=mixAdjustments(A,B,30);
  assert.deepEqual([m.halation,m.halationRadius,m.bloom,m.wbMode,kelvin(m.wbKelvin)],[3,1,0,5,6000]);
  const n=mixAdjustments(A,B,70);
  assert.deepEqual([n.halation,n.bloom,n.bloomRadius],[0,2,0]);
});
const sample=seed=>{
  const a=defaults(natural);
  a.sat=a.sat.map((_,i)=>(seed+i)%11-5);a.hue=a.hue.map((_,i)=>(seed*3+i)%15-7);a.light=a.light.map((_,i)=>(seed*5+2*i)%15-7);
  a.contrast=seed%5-2;a.shadows=seed%15-7;a.mix=a.mix.map((_,i)=>(seed*7+i)%15-7);a.sharpness=seed%8-5;
  a.tintHue=[0,1,2].map(i=>(seed+5*i)%12);a.tintStrength=[0,1,2].map(i=>(seed+i)%11);a.wbEnabled=seed&1;a.wb=[seed%15-7,3-seed%7];
  return a;
};
const recipe=(id,adjustments,base=natural)=>({version:1,id:'recipe/'+id,name:id,base,adjustments});
test('endpoints exact, identical sources, every share in range and between the sources',()=>{
  for(let s=1;s<30;s++){
    const A=sample(s),B=sample(s*7+3);
    assert.deepEqual(mixAdjustments(A,B,0),A);assert.deepEqual(mixAdjustments(A,B,100),B);
    for(let w=0;w<=100;w+=7){
      const m=mixRecipes(recipe('a',A),recipe('b',B),w,{id:'recipe/m',name:'Mix 01'}).adjustments;
      assert.deepEqual(mixAdjustments(A,A,w),A);
      m.sat.forEach((x,i)=>assert.ok((x-A.sat[i])*(x-B.sat[i])<=0));
    }
  }
});
test('tints across 11 -> 0, an off tint, WB on one side, refusals',()=>{
  const A=defaults(natural),B=defaults(natural);
  A.tintHue=[11,4,0];A.tintStrength=[6,0,0];B.tintHue=[1,8,0];B.tintStrength=[6,10,0];
  A.wbEnabled=0;A.wb=[5,5];B.wbEnabled=1;B.wb=[-4,2];
  const m=mixAdjustments(A,B,50);
  assert.deepEqual([m.tintHue,m.tintStrength],[[0,8,0],[6,5,0]]);
  assert.deepEqual([m.wbEnabled,m.wb],[1,[-2,1]]);
  assert.throws(()=>mixAdjustments(A,B,101));
  assert.throws(()=>mixRecipes(recipe('a',A),recipe('m',defaults(monochrome),monochrome),50,{id:'recipe/x',name:'X'}));
  const src=recipe('a',A),copy=mixRecipes(src,recipe('b',B),40,{id:'recipe/x',name:'X'});
  src.adjustments.sat[0]=5;assert.equal(copy.adjustments.sat[0],0);   // independent of its sources
});
import {makeCameraCopies,recoverCopies} from './camera-copies.mjs';
import {cameraBank} from './camera-bank.mjs';
test('a mix saves into the camera copy format and reads back exactly, its sources gone',()=>{
  const A=sample(4),B=sample(17);A.shading=B.shading=0;
  const a=recipe('a',A),b=recipe('b',B),m=mixRecipes(a,b,30,{id:'recipe/m',name:'Mix 01'});
  const bank=cameraBank([recipe('Base',defaults(natural))]);   // a plain base bank
  const bytes=makeCameraCopies([m],bank);                 // A and B are not in the library: the mix stands alone
  const [back]=recoverCopies([{name:'STUDY2B.DAT',bytes}]).recipes;
  assert.equal(back.name,'Mix 01');
  assert.deepEqual(back.adjustments,{...m.adjustments});
  assert.deepEqual(mixAdjustments(A,B,30),m.adjustments);
});

test('the freeform tone curve: the camera vectors, its mix in a recipe, the checks',()=>{
  const pts=r=>r.slice(1,1+2*r[0]);
  const ev=rows('rc_eval_vectors'),mv=rows('rc_mix_vectors');
  assert.ok(ev.length>=40&&mv.length>=15);
  for(const r of ev)assert.equal(rcEval(pts(r),r[17]),r[18],r.join(' '));
  for(const r of mv)assert.deepEqual(rcMix(pts(r),pts(r.slice(17)),r[34]),pts(r.slice(35)),r.join(' '));
  assert.equal(rcEval([],517),517);
  for(let v=0;v<256;v++)assert.equal(Math.trunc((rcLin(v)*255+511)/1023),v);
  assert.ok(rcCheck([])&&rcCheck([0,0,255,255])&&!rcCheck([0,0])&&!rcCheck([0,0,0,9])&&!rcCheck(Array(18).fill(1)));
  const A={...defaults(natural),curve:[0,0,128,160,255,255]},B=defaults(natural);
  assert.deepEqual(mixAdjustments(A,B,50).curve,[0,0,128,144,255,255]);
  assert.equal(mixAdjustments(A,B,100).curve,undefined);
  assert.deepEqual(mixAdjustments(A,B,0).curve,A.curve);
  assert.equal(mixAdjustments({...A,curve:[0,0,255,255]},B,50).curve,undefined);
  const r=mixRecipes(recipe('a',A),recipe('b',B),30,{id:'recipe/m',name:'m'});
  assert.equal(r.adjustments.curve.length,6);
  assert.throws(()=>mixRecipes(recipe('a',{...A,curve:[5,0,5,9]}),recipe('b',B),30,{id:'recipe/m',name:'m'}));
});

test('grain type: a choice, as CADCOLOR mixes it',()=>{
  const A={...defaults(natural),grain:2,grainType:3},B={...defaults(natural),grain:1,grainType:9},N=defaults(natural);
  assert.equal(mixAdjustments(A,B,50).grainType,3);       // a tie: A
  assert.equal(mixAdjustments(A,B,51).grainType,9);
  assert.equal(mixAdjustments(A,{...B,grain:0},80).grainType,3);   // only A has grain
  assert.equal(mixAdjustments(N,B,20).grainType,9);
});
