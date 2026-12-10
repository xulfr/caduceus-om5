import test from 'node:test';
import assert from 'node:assert/strict';
import {renderFinish} from './finish.mjs';
import {defaults,natural,validate} from './model.mjs';
import {cameraBank} from './camera-bank.mjs';

function lamp(){
  const image={width:11,height:11,data:new Uint8ClampedArray(11*11*4)};
  for(let p=3;p<image.data.length;p+=4)image.data[p]=255;
  for(let y=4;y<=6;y++)for(let x=4;x<=6;x++)image.data.fill(255,(y*11+x)*4,(y*11+x+1)*4);
  return image;
}
test('neutral is byte-identical; bloom diffuses white, halation produces a warm fringe',()=>{
  const source=lamp(),p=(5*11+3)*4,settings=defaults(natural);
  function sample(extra){
    const img=structuredClone(source);renderFinish(img,{...settings,...extra});return img.data;
  }
  assert.deepEqual(sample({}),source.data);
  const bloom=sample({bloom:5}),red=sample({halation:5});
  assert.ok(bloom[p]>0 && bloom[p]===bloom[p+2]);
  assert.ok(red[p]>red[p+1] && red[p+1]>red[p+2]);
  assert.ok(sample({halation:5,bloom:5})[p]>red[p]);
  assert.equal(red[0],0);assert.equal(red[(5*11+5)*4+1],255);
});
test('extended controls survive JSON; old recipes still load; unsupported bank writes fail',()=>{
  const r={version:1,id:'recipe/test',name:'Lamp',base:natural,adjustments:defaults(natural)};
  r.adjustments.halation=4;r.adjustments.mix[4]=-3;
  assert.deepEqual(validate(JSON.parse(JSON.stringify(r))),r);
  assert.throws(()=>cameraBank([r]),/Colour mix/);
  r.adjustments.mix[4]=0;assert.throws(()=>cameraBank([r]),/Halation/);
  r.adjustments.halation=-1;assert.throws(()=>validate(r));
  delete r.adjustments.halation;r.adjustments.sharpness=-2;r.adjustments.wbEnabled=0;
  const bank=cameraBank([r]);assert.equal(bank[32+42],254);assert.equal(bank[32+36],0);
});
