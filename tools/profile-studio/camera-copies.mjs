// CADCOLOR recipe archives (STUDY2A/B.DAT and MONO2A/B.DAT; omkit/modules/cadcolor/recfile.h): a 32-byte header
// ("CADR", version 2, generation, bank, count, home, record kind, built-in favourites, length), records
// {u16 length, u8 kind, u8 flags, payload}, then a u32 CRC. A colour payload is a 58-byte look_t and 40 editor bytes;
// a mono payload a 13-byte name and 10 values. A colour record saved from a blend carries a section after its 98 bytes
// (base, B, amount, adjustments); recovery reads the recipe's own values and skips it. Recipe format v2 (tag 2):
// u8 format (2), u8 n fields per part, then the recipe's own n fields (formatV2's order) and, with a blend, three more
// parts; recovery reads the recipe's own. An archive with tag 2 in a record is version 3 (else 2). The freeform tone
// curve (tag 3): u8 parts (1, or 3 with a blend), u8 flags, then each part as u8 n and n (in, out) pairs, the recipe's
// own first; an archive with tag 3 in a record is version 4.
import {defaults,natural,monochrome,validate,formatV2,validCurve,curvePoints} from './model.mjs';
import {crc32} from './camera-bank.mjs';
export const copiesMax=100;                 // the module's RAM ceiling per kind (STUDIO_COPIES, MONO_COPIES)
export const archiveMax=32+copiesMax*(4+3*98+4+1+58+4+2+4*8+4+2+3*(1+2*curvePoints))+4;   // every record with a blend,
                                                                                         // format v2 and curves
const COLOUR=1,MONO=2,FAV=1;
function cameraName(raw){
  const end=raw.indexOf(0);
  if(end<1 || raw[12]!==0)throw Error('invalid recipe name');
  const name=String.fromCharCode(...raw.subarray(0,end));
  if(!/^[ -~]+$/.test(name)||name.includes('@'))throw Error('invalid recipe name');
  return name;
}
// One colour copy: 98 bytes at p
function decodeColour(bytes,p,i,tag,n=98){
  const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  const at=n=>d.getInt8(p+n),values=(n,size)=>Array.from({length:size},(_,j)=>at(n+j));
  const name=cameraName(bytes.subarray(p+45,p+58));
  const a={...defaults(natural),hue:values(58,12),light:values(70,12),sat:values(24,12),
    wbEnabled:at(36),wb:values(37,2),contrast:at(39),shading:at(41),
    shadows:at(42),midtones:at(43),highlights:at(44),mix:values(82,6),
    tintHue:[at(88),at(90),at(92)],tintStrength:[at(89),at(91),at(93)],
    balance:at(94),blacks:at(95),whites:at(96),sharpness:at(97)};
  if(a.hue.some((v,j)=>v!==at(j)) || a.light.some((v,j)=>v!==at(j+12)) ||
     at(40)!==Math.max(-2,a.sharpness))throw Error('inconsistent colour or sharpness settings');
  for(let q=p+98;q<p+n;){                 // sections: tag, 0, u16 length, data
    if(p+n-q<4||bytes[q+1])throw Error('invalid record section');
    const t=bytes[q],len=d.getUint16(q+2,true);q+=4;
    if(len>p+n-q)throw Error('invalid record section');
    if(t===2){
      const f=len>=2?bytes[q+1]:0,parts=f?(len-2)/f:0;
      if(len<2||bytes[q]<2||!f||(parts!==1&&parts!==4))throw Error('invalid recipe format v2 section');
      formatV2.forEach((k,j)=>{if(j<f)a[k]=at(q-p+2+j)});
    }else if(t===3){
      const parts=len>=2?bytes[q]:0;
      if((parts!==1&&parts!==3)||(bytes[q+1]&~1))throw Error('invalid tone curve section');
      let r=q+2;const own=[];
      for(let k=0;k<parts;k++){
        const n=r<q+len?bytes[r]:255,c=n<=curvePoints&&r+1+2*n<=q+len?Array.from(bytes.subarray(r+1,r+1+2*n)):null;
        if(!c||!validCurve(c))throw Error('invalid tone curve section');
        if(!k)own.push(...c);
        r+=1+2*n;
      }
      if(r!==q+len)throw Error('invalid tone curve section');
      if(own.length)a.curve=own;
    }
    q+=len;
  }
  const id='recipe/camera-'+tag+crc32(bytes.subarray(p,p+98)).toString(16)+'-'+i;
  return validate({id,name,version:1,base:natural,adjustments:a});
}
// One archive file: its header and each record's payload (a payload longer than ours carries later fields: skipped)
function decodeV2({name,bytes},kind,size){
  if(bytes.length<36)throw Error('incomplete file');
  const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),word=p=>d.getUint32(p,true);
  if(String.fromCharCode(...bytes.subarray(0,4))!=='CADR' || ![2,3,4].includes(d.getUint16(4,true)) || d.getUint16(6,true)!==32 ||
     d.getUint16(22,true))throw Error('unknown archive version');
  const generation=word(8),bank=word(12),count=word(16),home=d.getInt8(20),length=word(28);
  if(length!==bytes.length)throw Error('incomplete file');
  if(crc32(bytes.subarray(0,length-4))!==word(length-4))throw Error('checksum mismatch');
  if(!generation || generation%2!==Number(/B\.DAT$/.test(name)) || bytes[21]!==kind || home<-1 || home>2)
    throw Error('invalid archive header');
  const records=[];let p=32;
  for(let i=0;i<count;i++){
    if(p+4>length-4)throw Error('invalid record');
    const n=d.getUint16(p,true),flags=bytes[p+3];
    if(bytes[p+2]!==kind || n<size || p+4+n>length-4 || (flags&~FAV))throw Error('invalid record');
    records.push({at:p+4,n,favourite:!!(flags&FAV)});p+=4+n;
  }
  if(p!==length-4)throw Error('invalid archive length');
  return {generation,bank,home,count,favourites:word(24),records};
}
function decodeColourV2(file){
  const h=decodeV2(file,COLOUR,98);
  return {generation:h.generation,bank:h.bank,home:h.home,
    recipes:h.records.map((r,i)=>decodeColour(file.bytes,r.at,i,'v2-',r.n))};
}
// The newest readable generation among the chosen files (the A and B slots of one kind)
function recover(files,pattern,what,decode){
  if(!files.length || files.length>2)throw Error('Select '+what+' from one card.');
  const valid=[],warnings=[],seen=new Set();
  for(const file of files){
    const name=file.name.toUpperCase();
    if(!pattern.test(name)||seen.has(name))throw Error('Select each archive slot once from one card.');
    seen.add(name);
    try{valid.push(decode({...file,name}))}catch(e){warnings.push(name+' — '+e.message)}
  }
  if(!valid.length)throw Error(warnings.join('. '));
  if(valid.some(v=>v.bank!==valid[0].bank))
    throw Error('These generations reference different banks. Choose one file to recover.');
  valid.sort((a,b)=>b.generation-a.generation);
  return {...valid[0],warnings};
}
export function recoverCopies(files){
  return recover(files,/^STUDY2[AB]\.DAT$/,'STUDY2A.DAT and/or STUDY2B.DAT',decodeColourV2);
}

// Archive bytes: records of one kind, generation 1 (slot B), no home, no favourites
function makeV2(kind,bank,payloads,version=2){
  const length=32+payloads.reduce((n,p)=>n+4+p.length,0)+4,bytes=new Uint8Array(length),view=new DataView(bytes.buffer);
  bytes.set([67,65,68,82]);view.setUint16(4,version,true);view.setUint16(6,32,true);
  view.setUint32(8,1,true);view.setUint32(12,bank,true);view.setUint32(16,payloads.length,true);
  view.setInt8(20,-1);bytes[21]=kind;view.setUint32(28,length,true);
  let p=32;
  for(const payload of payloads){view.setUint16(p,payload.length,true);bytes[p+2]=kind;bytes.set(payload,p+4);p+=4+payload.length;}
  view.setUint32(p,crc32(bytes.subarray(0,p)),true);
  return bytes;
}
// Seed a new copy library (STUDY2B.DAT, generation 1). The selected OM5F remains the read-only base bank.
// Camera-written generations on an existing card must be backed up first.
export function makeCameraCopies(recipes,bank){
  const size=bank.length;
  if(size<112 || size>832 || (size-32)%80)throw Error('Choose a valid STUDIO.BIN base bank.');
  const b=new DataView(bank.buffer,bank.byteOffset,size),count=(size-32)/80;
  if(b.getUint32(0)!==0x4f4d3546 || b.getUint32(4,true)!==size ||
     b.getUint16(12,true)!==1 || b.getUint16(14,true)!==count ||
     b.getUint32(8,true)!==crc32(bank.subarray(12)))throw Error('Invalid OM5F bank header or checksum.');
  if(!recipes.length||recipes.length>copiesMax)throw Error('A new camera copy library holds 1–'+copiesMax+' recipes.');
  const names=new Set();
  for(let i=0;i<count;i++){
    const field=bank.subarray(96+80*i,108+80*i),end=field.indexOf(0);
    names.add(String.fromCharCode(...(end<0?field:field.subarray(0,end))));
  }
  const payloads=recipes.map(recipe=>{
    validate(recipe);
    if(recipe.base!==natural)throw Error(recipe.name+' needs a different camera base.');
    if(!/^[ -~]{1,12}$/.test(recipe.name)||recipe.name.includes('@')||names.has(recipe.name))
      throw Error('Use a unique 1–12 character camera name: '+recipe.name);
    names.add(recipe.name);
    const a={...defaults(natural),...recipe.adjustments};
    for(const key of ['clarity','shading']){   // halation, glow and grain travel in format v2
      if(a[key])throw Error(recipe.name+' uses '+key+'; CADCOLOR cannot apply it. Use recipe JSON to keep this effect.');
    }
    if(a.grain>3)throw Error(recipe.name+' uses grain '+a.grain+'; CADCOLOR takes 0–3 (Off, Low, Medium, High).');
    const p=new Uint8Array(98);
    p.set([...a.hue,...a.light,...a.sat,a.wbEnabled,...a.wb,a.contrast,Math.max(-2,a.sharpness),
      a.shading,a.shadows,a.midtones,a.highlights].map(v=>v&255),0);
    p.set(new TextEncoder().encode(recipe.name),45);
    const tints=a.tintHue.flatMap((h,j)=>[h,a.tintStrength[j]]);
    p.set([...a.hue,...a.light,...a.mix,...tints,a.balance,a.blacks,a.whites,a.sharpness].map(v=>v&255),58);
    const v2=formatV2.map(k=>a[k]??0),curve=a.curve??[];
    const sections=[...(v2.some(Boolean)?[2,0,2+v2.length,0,2,v2.length,...v2.map(v=>v&255)]:[]),
      ...(curve.length?[3,0,3+curve.length,0,1,0,curve.length/2,...curve]:[])];
    if(!sections.length)return {p,version:2};
    const q=new Uint8Array(98+sections.length);q.set(p);q.set(sections,98);
    return {p:q,version:curve.length?4:3};
  });
  return makeV2(COLOUR,crc32(bank),payloads.map(x=>x.p),Math.max(...payloads.map(x=>x.version)));
}

// Mono records: a 13-byte name and 10 signed values, in the camera editor's row order.
const monoKeys=['filter','filterLevel','toning','filmGrain','contrast','sharpness','shading','highlights','midtones','shadows'];
const monoLo=[0,0,0,0,-2,-2,-5,-7,-7,-7], monoHi=[8,3,4,3,2,2,5,7,7,7];
export const monoPresets=['Neutral','Red Filter','Yellow Sky','Sepia Print','Grain Std','Hard Mono'];
function decodeMonoCopy(bytes,p,i,tag){
  const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  const name=cameraName(bytes.subarray(p,p+13));
  const v=monoKeys.map((_,j)=>d.getInt8(p+13+j));
  if(v.some((x,j)=>x<monoLo[j]||x>monoHi[j]))throw Error('setting out of range');
  const adjustments={...defaults(monochrome),...Object.fromEntries(monoKeys.map((k,j)=>[k,v[j]]))};
  const id='recipe/mono-'+tag+crc32(bytes.subarray(p,p+23)).toString(16)+'-'+i;
  return validate({id,name,version:1,base:monochrome,adjustments});
}
function decodeMonoV2(file){
  const h=decodeV2(file,MONO,23);
  if(h.bank)throw Error('invalid archive header');
  return {generation:h.generation,home:h.home,recipes:h.records.map((r,i)=>decodeMonoCopy(file.bytes,r.at,i,'v2-'))};
}
export function recoverMonoCopies(files){
  return recover(files,/^MONO2[AB]\.DAT$/,'MONO2A.DAT and/or MONO2B.DAT',decodeMonoV2);
}
// A new mono copy library (MONO2B.DAT, generation 1). The camera's six presets stay built in.
export function makeMonoCopies(recipes){
  if(!recipes.length||recipes.length>copiesMax)throw Error('A new camera mono library holds 1–'+copiesMax+' monochrome recipes.');
  const names=new Set(monoPresets);
  const payloads=recipes.map(recipe=>{
    validate(recipe);
    if(recipe.base!==monochrome)throw Error(recipe.name+' is not a monochrome recipe.');
    if(!/^[ -~]{1,12}$/.test(recipe.name)||recipe.name.includes('@')||names.has(recipe.name))
      throw Error('Use a unique 1–12 character camera name: '+recipe.name);
    names.add(recipe.name);
    const a={...defaults(monochrome),...recipe.adjustments},v=monoKeys.map(k=>a[k]);
    const bad=monoKeys.find((k,j)=>v[j]<monoLo[j]||v[j]>monoHi[j]);
    if(bad)throw Error(recipe.name+': '+bad+' is outside the camera’s range.');
    const p=new Uint8Array(23);
    p.set(new TextEncoder().encode(recipe.name),0);
    v.forEach((x,j)=>{p[13+j]=x&255;});
    return p;
  });
  return makeV2(MONO,0,payloads);
}
