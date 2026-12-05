// CADCOLOR 0.5 archive v1. The little-endian C layout is fixed for E148.
// 5 u32s, 8 x (58-byte look_t + 40 editor bytes), then a u32 CRC.
import {defaults,natural,validate} from './model.mjs';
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
