// CADCOLOR 0.5 archive v1. The little-endian C layout is fixed for E148.
// 5 u32s, 8 x (58-byte look_t + 40 editor bytes), then a u32 CRC.
import {defaults,natural,monochrome,validate} from './model.mjs';
import {crc32} from './camera-bank.mjs';
export const archiveSize=808;
function decodeSlot({name,bytes}){
  if(bytes.length!==archiveSize)throw Error('incomplete file');
  const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),word=p=>d.getUint32(p,true);
  if(word(0)!==1)throw Error('unknown archive version');
  const generation=word(4),bank=word(8),count=word(16);
  if(!generation || (generation%2)!==Number(name==='STUDYB.DAT') || count>8)throw Error('invalid archive header');
  if(crc32(bytes.subarray(0,804))!==word(804))throw Error('checksum mismatch');
  const recipes=[];
  for(let i=0;i<count;i++){
    const p=20+98*i,at=n=>d.getInt8(p+n),values=(n,size)=>Array.from({length:size},(_,j)=>at(n+j));
    const rawName=bytes.subarray(p+45,p+58),end=rawName.indexOf(0);
    if(end<1 || rawName[12]!==0)throw Error('invalid recipe name');
    const name=String.fromCharCode(...rawName.subarray(0,end));
    if(!/^[ -~]+$/.test(name)||name.includes('@'))throw Error('invalid recipe name');
    const a={...defaults(natural),hue:values(58,12),light:values(70,12),sat:values(24,12),
      wbEnabled:at(36),wb:values(37,2),contrast:at(39),shading:at(41),
      shadows:at(42),midtones:at(43),highlights:at(44),mix:values(82,6),
      tintHue:[at(88),at(90),at(92)],tintStrength:[at(89),at(91),at(93)],
      balance:at(94),blacks:at(95),whites:at(96),sharpness:at(97)};
    if(a.hue.some((v,j)=>v!==at(j)) || a.light.some((v,j)=>v!==at(j+12)) ||
       at(40)!==Math.max(-2,a.sharpness))throw Error('inconsistent colour or sharpness settings');
    const id='recipe/camera-'+crc32(bytes.subarray(p,p+98)).toString(16)+'-'+i;
    recipes.push(validate({id,name,version:1,base:natural,adjustments:a}));
  }
  return {generation,bank,recipes};
}
export function recoverCopies(files){
  if(!files.length || files.length>2)throw Error('Select STUDYA.DAT, STUDYB.DAT or both from one card.');
  const valid=[],warnings=[],seen=new Set();
  for(const file of files){
    const name=file.name.toUpperCase();
    if(!/^STUDY[AB]\.DAT$/.test(name)||seen.has(name))throw Error('Select each archive slot once from one card.');
    seen.add(name);
    try{valid.push(decodeSlot({...file,name}))}catch(e){warnings.push(name+' — '+e.message)}
  }
  if(!valid.length)throw Error(warnings.join('. '));
  if(valid.length===2 && valid[0].bank!==valid[1].bank)throw Error('These generations reference different banks. Choose one file to recover.');
  valid.sort((a,b)=>b.generation-a.generation);
  return {...valid[0],warnings};
}

// Seed a new copy library. The selected OM5F remains the read-only base bank.
// Camera-written generations on an existing card must be backed up first.
export function makeCameraCopies(recipes,bank){
  const size=bank.length;
  if(size<112 || size>832 || (size-32)%80)throw Error('Choose a valid STUDIO.BIN base bank.');
  const b=new DataView(bank.buffer,bank.byteOffset,size),count=(size-32)/80;
  if(b.getUint32(0)!==0x4f4d3546 || b.getUint32(4,true)!==size ||
     b.getUint16(12,true)!==1 || b.getUint16(14,true)!==count ||
     b.getUint32(8,true)!==crc32(bank.subarray(12)))throw Error('Invalid OM5F bank header or checksum.');
  if(!recipes.length||recipes.length>8)throw Error('A new camera copy library holds 1–8 recipes.');
  const names=new Set();
  for(let i=0;i<count;i++){
    const field=bank.subarray(96+80*i,108+80*i),end=field.indexOf(0);
    names.add(String.fromCharCode(...(end<0?field:field.subarray(0,end))));
  }
  const bytes=new Uint8Array(archiveSize),view=new DataView(bytes.buffer);
  const word=(offset,v)=>view.setUint32(offset,v,true);
  word(0,1);word(4,1);word(8,crc32(bank));word(16,recipes.length);
  recipes.forEach((recipe,i)=>{
    validate(recipe);
    if(recipe.base!==natural)throw Error(recipe.name+' needs a different camera base.');
    if(!/^[ -~]{1,12}$/.test(recipe.name)||recipe.name.includes('@')||names.has(recipe.name))
      throw Error('Use a unique 1–12 character camera name: '+recipe.name);
    names.add(recipe.name);
    const a={...defaults(natural),...recipe.adjustments};
    for(const key of ['bloom','halation','grain','clarity','shading']){
      if(a[key])throw Error(recipe.name+' uses '+key+'; CADCOLOR 0.5 cannot apply it. Use recipe JSON to keep this effect.');
    }
    const p=20+i*98;
    bytes.set([...a.hue,...a.light,...a.sat,a.wbEnabled,...a.wb,a.contrast,Math.max(-2,a.sharpness),
      a.shading,a.shadows,a.midtones,a.highlights],p);
    bytes.set(new TextEncoder().encode(recipe.name),p+45);
    const tints=a.tintHue.flatMap((h,j)=>[h,a.tintStrength[j]]);
    bytes.set([...a.hue,...a.light,...a.mix,...tints,a.balance,a.blacks,a.whites,a.sharpness],p+58);
  });
  word(804,crc32(bytes.subarray(0,804)));
  return bytes;
}

// CADCOLOR mono archive v1 (MONOA.DAT / MONOB.DAT): 4 u32s (version, generation, favourites, count),
// 8 x (13-byte name + 10 signed values), then a u32 CRC. Values in the camera editor's row order.
export const monoSize=204;
const monoKeys=['filter','filterLevel','toning','filmGrain','contrast','sharpness','shading','highlights','midtones','shadows'];
const monoLo=[0,0,0,0,-2,-2,-5,-7,-7,-7], monoHi=[8,3,4,3,2,2,5,7,7,7];
export const monoPresets=['Neutral','Red Filter','Yellow Sky','Sepia Print','Grain Std','Hard Mono'];
function decodeMono({name,bytes}){
  if(bytes.length!==monoSize)throw Error('incomplete file');
  const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),word=p=>d.getUint32(p,true);
  if(word(0)!==1)throw Error('unknown archive version');
  const generation=word(4),count=word(12);
  if(!generation || (generation%2)!==Number(name==='MONOB.DAT') || count>8)throw Error('invalid archive header');
  if(crc32(bytes.subarray(0,200))!==word(200))throw Error('checksum mismatch');
  const recipes=[];
  for(let i=0;i<count;i++){
    const p=16+23*i,raw=bytes.subarray(p,p+13),end=raw.indexOf(0);
    if(end<1)throw Error('invalid recipe name');
    const name=String.fromCharCode(...raw.subarray(0,end));
    if(!/^[ -~]+$/.test(name)||name.includes('@'))throw Error('invalid recipe name');
    const v=monoKeys.map((_,j)=>d.getInt8(p+13+j));
    if(v.some((x,j)=>x<monoLo[j]||x>monoHi[j]))throw Error('setting out of range');
    const adjustments={...defaults(monochrome),...Object.fromEntries(monoKeys.map((k,j)=>[k,v[j]]))};
    const id='recipe/mono-'+crc32(bytes.subarray(p,p+23)).toString(16)+'-'+i;
    recipes.push(validate({id,name,version:1,base:monochrome,adjustments}));
  }
  return {generation,recipes};
}
export function recoverMonoCopies(files){
  if(!files.length || files.length>2)throw Error('Select MONOA.DAT, MONOB.DAT or both from one card.');
  const valid=[],warnings=[],seen=new Set();
  for(const file of files){
    const name=file.name.toUpperCase();
    if(!/^MONO[AB]\.DAT$/.test(name)||seen.has(name))throw Error('Select each archive slot once from one card.');
    seen.add(name);
    try{valid.push(decodeMono({...file,name}))}catch(e){warnings.push(name+' — '+e.message)}
  }
  if(!valid.length)throw Error(warnings.join('. '));
  valid.sort((a,b)=>b.generation-a.generation);
  return {...valid[0],warnings};
}
// A new mono copy library, written as generation 1 (MONOB.DAT). The camera's six presets stay built in.
export function makeMonoCopies(recipes){
  if(!recipes.length||recipes.length>8)throw Error('A new camera mono library holds 1–8 monochrome recipes.');
  const bytes=new Uint8Array(monoSize),view=new DataView(bytes.buffer),names=new Set(monoPresets);
  view.setUint32(0,1,true);view.setUint32(4,1,true);view.setUint32(12,recipes.length,true);
  recipes.forEach((recipe,i)=>{
    validate(recipe);
    if(recipe.base!==monochrome)throw Error(recipe.name+' is not a monochrome recipe.');
    if(!/^[ -~]{1,12}$/.test(recipe.name)||recipe.name.includes('@')||names.has(recipe.name))
      throw Error('Use a unique 1–12 character camera name: '+recipe.name);
    names.add(recipe.name);
    const a={...defaults(monochrome),...recipe.adjustments},v=monoKeys.map(k=>a[k]);
    const bad=monoKeys.find((k,j)=>v[j]<monoLo[j]||v[j]>monoHi[j]);
    if(bad)throw Error(recipe.name+': '+bad+' is outside the camera’s range.');
    const p=16+23*i;
    bytes.set(new TextEncoder().encode(recipe.name),p);
    v.forEach((x,j)=>view.setInt8(p+13+j,x));
  });
  view.setUint32(200,crc32(bytes.subarray(0,200)),true);
  return bytes;
}
