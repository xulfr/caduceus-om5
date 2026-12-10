import {Library,catalog,natural,monochrome,available,defaults,parseImport,kelvin} from './model.mjs';
import {archiveMax,recoverCopies,makeCameraCopies,recoverMonoCopies,makeMonoCopies} from './camera-copies.mjs';
import {renderFinish} from './finish.mjs';
import {cameraBank} from './camera-bank.mjs';
const el=id=>document.getElementById(id);
const browserCard={getItem:k=>localStorage.getItem(k),setItem:(k,v)=>localStorage.setItem(k,v)};
const lib=new Library(browserCard);
let folderCard;
function cardStorage(folder){
  const filename='caduceus-profiles-v1.json';
  return {
    async getItem(){
      // Check the directory itself first. A disconnected volume is not an empty library.
      await folder.values().next();
      let file;
      try{file=await folder.getFileHandle(filename)}catch(e){if(e.name==='NotFoundError')return null;throw e}
      const snapshot=await file.getFile();
      if(snapshot.size>1024*1024)throw Error('Card index is too large.');
      return snapshot.text();
    },
    async setItem(key,contents){
      const file=await folder.getFileHandle(filename,{create:true});
      const stream=await file.createWritable();
      try{await stream.write(contents);await stream.close()}catch(e){try{await stream.abort()}catch{}throw e}
    }
  };
}
let page='scp',group='All',cursor=natural,draft,original,sourceId,tool=0,channel=0,epoch=0;
let applied=catalog[0],photo;
const canvas=document.querySelector('canvas'),ctx=canvas.getContext('2d');
function tell(text){el('message').textContent=text}
async function safe(fn){try{return await fn()}catch(e){tell(e.message)}}
function button(text,fn){const b=document.createElement('button');b.textContent=text;b.onclick=fn;return b}
function choices(select,items,value){select.replaceChildren(...items.map(([text,id])=>new Option(text,id)));select.value=value}
function picture(r){
  const base=r.base||r.id, mono=base==='stock/monochrome', simulated=mono||base===natural;
  el('sample').textContent=simulated?'Sample preview · '+r.name:'Reference photo · native rendering required';
  if(!photo)return;
  const dst=ctx.createImageData(photo.width,photo.height);
  if(simulated){
    const f={...defaults(natural),shading:0,...r.adjustments};
    if(!f.wbEnabled)f.wb=null;
    window.render(photo,dst,f);
    renderFinish(dst,f);
    if(mono)for(let i=0;i<dst.data.length;i+=4){
      const y=.299*dst.data[i]+.587*dst.data[i+1]+.114*dst.data[i+2];dst.data[i]=dst.data[i+1]=dst.data[i+2]=y;
    }
    ctx.putImageData(dst,0,0);
  }else ctx.putImageData(photo,0,0);
}
function entries(){return lib.entries.filter(r=>group==='All'||(group==='Favourites'?lib.data.favourites.includes(r.id):group==='Recipes'?!!r.base:r.group===group))}
function draw(){
  for(const p of ['scp','browse','editor'])el(p).hidden=p!==page;
  el('current').textContent=applied.name;el('active').textContent='Active profile · '+applied.name;
  if(page==='scp'){picture(applied);return}
  if(page==='editor'){drawEditor();return}
  el('tabs').replaceChildren(...['All','Favourites','Recipes','Stock','Art'].map(g=>{
    const b=button(g,()=>{group=g;draw()});b.setAttribute('aria-pressed',g===group);return b;
  }));
  const rows=entries();if(!rows.some(r=>r.id===cursor))cursor=rows[0]?.id;
  el('list').replaceChildren(...rows.map(r=>{
    const b=button(r.name,()=>{cursor=r.id;draw()});
    const mark=document.createElement('span');mark.textContent=[lib.data.favourites.includes(r.id)?'★':'',r.id===lib.active?(r.base&&JSON.stringify(r)!==JSON.stringify(applied)?'Saved revision':'Active'):''].filter(Boolean).join(' ');
    b.append(mark);b.setAttribute('aria-current',r.id===cursor);return b;
  }));
  if(!rows.length)el('list').textContent=group==='Favourites'?'No favourites on this card.':'No recipes on this card.';
  const r=lib.lookup(cursor);
  el('use').disabled=!r;el('edit').disabled=!lib.writable||!r;el('star').disabled=!lib.writable||!r;
  el('create').disabled=el('import').disabled=el('recover').disabled=!lib.writable;el('camera-bank').disabled=el('seed').disabled=!lib.data.recipes.length;el('mono-seed').disabled=!lib.data.recipes.some(x=>x.base===monochrome);el('export').disabled=!r?.base;el('remove').hidden=!r?.base;
  el('star').textContent=lib.data.favourites.includes(cursor)?'Unfavourite':'Favourite';
  el('edit').textContent=r?.base?'Edit recipe':'Use as base';
  picture(r||applied);
}
async function mount(){
  const token=++epoch;
  lib.storage=el('card').value==='folder'?folderCard:browserCard;
  await lib.mount(el('card').value);if(token!==epoch)return;
  page='scp';group='All';cursor=lib.active;applied=lib.lookup(cursor);draft=null;
  tell(lib.error?'Card unavailable · '+lib.error:lib.card?'':'Card removed · stock profiles available');draw();
}
function browse(){page='browse';cursor=lib.active;group='All';draw();el('list').querySelector('[aria-current=true]')?.scrollIntoView({block:'nearest'})}
function leave(){page='scp';draft=null;draw()}
async function apply(){
  const id=cursor,token=epoch;
  if(!id)return;
  if(lib.lookup(id)?.base){
    try{
      const raw=await lib.storage.getItem('profile-studio/'+lib.card);
      if(token!==epoch || page!=='browse' || cursor!==id)return;
      if(raw!==lib.raw)throw Error('Card changed.');
    }catch(e){if(token!==epoch)return;await mount();tell('Card changed. Choose the profile again.');return}
  }
  lib.apply(id);applied=structuredClone(lib.lookup(id));leave();tell('Profile selected.');
}
function begin(from){
  const r=from||catalog[0];sourceId=r.base?r.id:null;
  const base=r.base||r.id;
  draft={version:1,id:sourceId||newId(),name:sourceId?r.name:r.name+' study',base,adjustments:{...defaults(base),...structuredClone(r.adjustments||{})}};
  original=structuredClone(draft);tool=channel=0;page='editor';tell('');draw();
}
function newId(){return 'recipe/'+crypto.randomUUID()}
function drawEditor(){
  el('edTitle').textContent=sourceId?'Edit recipe':'New recipe';el('name').value=draft.name;
  choices(el('base'),catalog.map(r=>[r.name,r.id]),draft.base);
  const fields=available(draft.base),c=fields[tool];
  const sections=new Map();
  const groups={contrast:'Tone',shadows:'Tone',midtones:'Tone',highlights:'Tone',blacks:'Tone',whites:'Tone',
    tintHue:'Toning',tintStrength:'Toning',balance:'Toning',wb:'White balance',wbEnabled:'White balance',
    sharpness:'Detail',clarity:'Detail',grain:'Effects',shading:'Effects',halation:'Effects',bloom:'Effects',
    halationRadius:'Effects',halationThreshold:'Effects',bloomRadius:'Effects',bloomThreshold:'Effects',
    wbMode:'White balance',wbKelvin:'White balance'};
  fields.forEach((field,index)=>{
    const name=groups[field.key]||'Colour';
    if(!sections.has(name)){const g=document.createElement('optgroup');g.label=name;sections.set(name,g)}
    sections.get(name).append(new Option(field.name,index));
  });
  el('control').replaceChildren(...sections.values());el('control').value=tool;
  const previewOnly=['clarity','grain','shading','halation','bloom','halationRadius','halationThreshold','bloomRadius','bloomThreshold'].includes(c?.key);
  const savedOnly=['wbMode','wbKelvin'].includes(c?.key);
  el('scope').textContent=previewOnly?'Browser preview · retained in recipe JSON':savedOnly?'Saved in the recipe · not yet set on the camera':'';

  choices(el('lane'),(c?.lanes||[]).map((s,i)=>[s,i]),channel);
  el('controlLabel').hidden=el('valueLabel').hidden=el('reset').hidden=!c;
  el('laneLabel').hidden=!c?.lanes;el('copy').hidden=!sourceId;
  if(c){const v=c.lanes?draft.adjustments[c.key][channel]:draft.adjustments[c.key];el('value').min=c.min??-c.limit;el('value').max=c.limit;el('value').value=v;el('reading').value=reading(c,v)}
  picture(draft);
}
function reading(c,v){
  if(c.names)return c.names[v];
  if(c.key==='tintHue')return ['Yellow','Orange','Orange-red','Red','Magenta','Violet','Blue','Blue-cyan','Cyan','Green-cyan','Green','Yellow-green'][v];
  if(c.key==='wbEnabled')return v?'Apply shift':'Keep current';
  if(c.key==='wbKelvin')return kelvin(v)+' K';
  if(['grain','halation','bloom'].includes(c.key)&&v===0)return 'Off';
  return v;
}
function setValue(v){
  const c=available(draft.base)[tool];
  if(c.lanes)draft.adjustments[c.key][channel]=v;else draft.adjustments[c.key]=v;
  el('reading').value=reading(c,v);el('value').value=v;picture(draft);
}
async function save(copy){
  const token=epoch;
  const r=structuredClone(draft);r.name=r.name.trim();
  if(copy){r.id=newId();if(r.name===original.name)r.name=r.name.slice(0,43)+' copy'}
  await lib.save(r,!!sourceId&&!copy);if(token!==epoch)return;cursor=r.id;group='Recipes';page='browse';draw();tell('Saved to card '+lib.card+'. Select OK to use it.');
}
el('folder').hidden=!window.showDirectoryPicker;
el('folder').onclick=()=>safe(async()=>{
  let dir;
  try{dir=await window.showDirectoryPicker({mode:'readwrite'})}catch(e){if(e.name==='AbortError')return;throw e}
  folderCard=cardStorage(dir);
  let option=el('card').querySelector('[value=folder]');
  if(!option){option=new Option('','folder');el('card').add(option)}
  option.textContent=dir.name;el('card').value='folder';await mount();
});
el('card').onchange=mount;el('open').onclick=browse;el('use').onclick=apply;el('back').onclick=leave;el('shutter').onclick=()=>{leave();tell('Returned to shooting.')};
el('edit').onclick=()=>begin(lib.lookup(cursor));el('create').onclick=()=>begin();el('cancel').onclick=()=>{page='browse';draw()};
el('name').oninput=e=>{draft.name=e.target.value};el('base').onchange=e=>{
  const base=e.target.value, next=defaults(base);
  for(const k of Object.keys(next))if(Object.hasOwn(draft.adjustments,k))next[k]=draft.adjustments[k];
  draft.base=base;draft.adjustments=next;tool=channel=0;drawEditor();
};
el('control').onchange=e=>{tool=Number(e.target.value);channel=0;drawEditor()};
el('lane').onchange=e=>{channel=Number(e.target.value);drawEditor()};
el('value').oninput=e=>setValue(+e.target.value);el('reset').onclick=()=>setValue(available(draft.base)[tool].initial??0);
el('revert').onclick=()=>{draft=structuredClone(original);tool=channel=0;drawEditor()};
el('editor').onsubmit=e=>{e.preventDefault();safe(()=>save(false))};el('copy').onclick=()=>safe(()=>save(true));
el('star').onclick=()=>safe(async()=>{await lib.favourite(cursor);draw()});
el('remove').onclick=()=>safe(async()=>{
  const r=lib.lookup(cursor),token=epoch;
  if(!r?.base||!confirm('Delete “'+r.name+'” from this card?'))return;
  await lib.remove(r.id);if(token!==epoch)return;
  if(lib.active===r.id){lib.apply(lib.stockFallback);applied=lib.lookup(lib.active)}
  draw();tell('Recipe deleted.');
});
el('seed').onclick=()=>{
  tell('Choose the STUDIO.BIN for your new copy library.');
  el('base-bank').click();
};
el('base-bank').onchange=async e=>{
  const file=e.target.files[0],token=epoch;e.target.value='';if(!file)return;
  try{
    if(file.size>832)throw Error('Choose the camera’s STUDIO.BIN base bank.');
    const bank=new Uint8Array(await file.arrayBuffer());if(token!==epoch)return;
    const colour=lib.data.recipes.filter(r=>r.base===natural),skipped=lib.data.recipes.length-colour.length;
    const archive=makeCameraCopies(colour,bank);
    download(new Blob([archive],{type:'application/octet-stream'}),'STUDY2B.DAT');
    tell('New library downloaded. Use beside that STUDIO.BIN in a folder with no existing STUDY2A.DAT or STUDY2B.DAT.'+
      (skipped?' '+skipped+' recipe(s) on other bases were left out; monochrome ones go in the mono library.':''));
  }catch(err){if(token===epoch)tell(err.message)}
};
el('mono-seed').onclick=()=>safe(()=>{
  const mono=lib.data.recipes.filter(r=>r.base===monochrome);
  download(new Blob([makeMonoCopies(mono)],{type:'application/octet-stream'}),'MONO2B.DAT');
  tell('Mono library downloaded. Put MONO2B.DAT in OMKIT/CADCOLOR on a card with no existing MONO2A.DAT or MONO2B.DAT.');
});
el('recover').onclick=()=>el('archives').click();
el('archives').onchange=async e=>{
  const files=[...e.target.files],token=epoch;e.target.value='';
  if(!files.length)return;
  try{
    if(files.length>2)throw Error('Choose at most two archive slots (A and B of one kind).');
    const mono=files.every(f=>/^mono2[ab]\.dat$/i.test(f.name));
    const slots=await Promise.all(files.map(async f=>({name:f.name,
      bytes:f.size<=archiveMax?new Uint8Array(await f.arrayBuffer()):new Uint8Array()})));
    const {recipes,generation,warnings}=(mono?recoverMonoCopies:recoverCopies)(slots);
    if(token!==epoch)return;
    const fresh=recipes.filter(r=>!lib.lookup(r.id));
    if(fresh.length)await lib.write(card=>card.recipes.push(...fresh));
    if(token!==epoch)return;
    page='browse';group='Recipes';cursor=recipes[0]?.id;draw();
    tell('Generation '+generation+' · '+fresh.length+' imported, '+(recipes.length-fresh.length)+' already present. '+warnings.join('. '));
  }catch(err){if(token===epoch)tell(err.message)}
};
el('import').onclick=()=>el('file').click();el('file').onchange=async e=>{
  const f=e.target.files[0],token=epoch;e.target.value='';if(!f)return;
  try{if(f.size>16384)throw Error('Recipe exceeds 16 KiB.');
    const r=parseImport(await f.text());if(token!==epoch)return;
    await lib.save(r);if(token!==epoch)return;page='browse';group='Recipes';cursor=r.id;draw();tell('Recipe imported.');
  }catch(err){if(token===epoch)tell(err.message)}
};
function download(blob,name){
  const url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
}
el('export').onclick=()=>{const r=lib.lookup(cursor);download(new Blob([JSON.stringify(r,null,2)],{type:'application/json'}),r.id.slice(7)+'.json')};
el('camera-bank').onclick=()=>safe(()=>download(new Blob([cameraBank(lib.data.recipes.filter(r=>r.base===natural))],{type:'application/octet-stream'}),'STUDIO.BIN'));
window.addEventListener('storage',e=>{if(lib.card&&(e.key===null||e.key==='profile-studio/'+lib.card))mount()});
document.addEventListener('keydown',e=>{
  if(e.key==='Escape'){e.preventDefault();if(page==='editor'){page='browse';draw()}else leave();return}
  if(e.target.matches('input,select,textarea')||e.altKey||e.ctrlKey||e.metaKey)return;
  if(page==='browse'&&['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.key)){
    const all=entries(),n=all.length;if(!n)return;e.preventDefault();
    const step=['ArrowLeft','ArrowUp'].includes(e.key)?-1:1;
    cursor=all[(all.findIndex(r=>r.id===cursor)+step+n)%n].id;draw();
    el('list').querySelector('[aria-current=true]')?.focus();
  }else if(e.key==='Enter' && (e.target.closest('#list')||!e.target.matches('button'))){
    if(page==='browse'){e.preventDefault();apply()}else if(page==='scp'){e.preventDefault();browse()}
  }
});
mount();const image=new Image();image.onload=()=>{canvas.height=Math.round(canvas.width*image.height/image.width);ctx.drawImage(image,0,0,canvas.width,canvas.height);
  photo=ctx.getImageData(0,0,canvas.width,canvas.height);draw()};image.src='../../looklab/samples/taxi.jpg';
