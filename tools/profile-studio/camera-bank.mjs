// The card module consumes the standard OM5F v1 subset. Reject loss instead of
// silently changing a base, clipping a name or dropping library entries.
import {validate,natural,extended} from './model.mjs';
export function cameraBank(recipes){
  if(!recipes.length || recipes.length>10)throw Error('Choose a card with 1–10 recipes to export.');
  const names=new Set();
  const bytes=new Uint8Array(32+80*recipes.length), view=new DataView(bytes.buffer);
  bytes.set([79,77,53,70]);view.setUint32(4,bytes.length,true);
  view.setUint16(12,1,true);view.setUint16(14,recipes.length,true);
  recipes.forEach((recipe,i)=>{
    const r=validate(recipe),a=r.adjustments,p=32+80*i;
    if(r.base!==natural)throw Error(r.name+' uses a base the camera adapter cannot apply.');
    for(const c of extended){
      if(c.key==='wbEnabled' || c.key==='sharpness' && (a.sharpness??0)>=-2)continue;
      if([a[c.key]??0].flat().some(v=>v!==0))throw Error(r.name+' uses '+c.name+' which the camera bank cannot reproduce. Export recipe JSON to keep it.');
    }
    if(r.name!==r.name.trim() || r.name.length>12 || !/^[ -~]+$/.test(r.name) || r.name.includes('@'))
      throw Error('Camera names must be 1–12 printable ASCII characters without @: '+r.name);
    if(names.has(r.name))throw Error('Camera names must be unique: '+r.name);
    names.add(r.name);
    bytes.set(a.hue,p);bytes.set(a.light,p+12);bytes.set(a.sat,p+24);
    bytes[p+36]=a.wbEnabled??1;bytes.set(a.wb,p+37);bytes[p+41]=a.contrast;bytes[p+42]=a.sharpness??0;
    bytes.set([a.shadows,a.midtones,a.highlights],p+44);
    bytes.set(new TextEncoder().encode(r.name),p+64);
  });
  view.setUint32(8,crc32(bytes.subarray(12)),true);return bytes;
}
export function crc32(bytes){
  let crc=0xffffffff;
  for(const v of bytes){crc^=v;for(let i=0;i<8;i++)crc=(crc>>>1)^((crc&1)?0xedb88320:0)}
  return (crc^0xffffffff)>>>0;
}
