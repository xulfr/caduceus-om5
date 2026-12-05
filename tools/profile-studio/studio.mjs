import {Library,catalog,natural,available,defaults,parseImport} from './model.mjs';
const el=id=>document.getElementById(id);
const lib=new Library({getItem:k=>localStorage.getItem(k),setItem:(k,v)=>localStorage.setItem(k,v)});
let page='scp',group='All',cursor=natural,draft,original,sourceId,tool=0,channel=0,epoch=0;
let applied=catalog[0],photo;
const canvas=document.querySelector('canvas'),ctx=canvas.getContext('2d');
function tell(text){el('message').textContent=text}
function safe(fn){try{return fn()}catch(e){tell(e.message)}}
function button(text,fn){const b=document.createElement('button');b.textContent=text;b.onclick=fn;return b}
function choices(select,items,value){select.replaceChildren(...items.map(([text,id])=>new Option(text,id)));select.value=value}
function picture(r){
  const base=r.base||r.id, mono=base==='stock/monochrome', simulated=mono||base===natural;
  el('sample').textContent=simulated?'Sample preview · '+r.name:'Reference photo · native rendering required';
  if(!photo)return;
  const dst=ctx.createImageData(photo.width,photo.height);
  if(simulated){
    const f={...defaults(natural),shading:0,...r.adjustments};
    window.render(photo,dst,f);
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
    const mark=document.createElement('span');mark.textContent=[lib.data.favourites.includes(r.id)?'★':'',r.id===lib.active?'Active':''].filter(Boolean).join(' ');
    b.append(mark);b.setAttribute('aria-current',r.id===cursor);return b;
  }));
  if(!rows.length)el('list').textContent=group==='Favourites'?'No favourites on this card.':'No recipes on this card.';
  const r=lib.lookup(cursor);
  el('use').disabled=!r;el('edit').disabled=!lib.writable||!r;el('star').disabled=!lib.writable||!r;
  el('create').disabled=el('import').disabled=!lib.writable;el('export').disabled=!r?.base;
  el('star').textContent=lib.data.favourites.includes(cursor)?'Unfavourite':'Favourite';
  el('edit').textContent=r?.base?'Edit recipe':'Use as base';
  picture(r||applied);
}
function mount(){
  epoch++;lib.mount(el('card').value);page='scp';group='All';cursor=natural;applied=catalog[0];draft=null;
  tell(lib.error?'Card unavailable · '+lib.error:lib.card?'':'Card removed · stock profiles available');draw();
}
function browse(){page='browse';cursor=lib.active;group='All';draw();el('list').querySelector('[aria-current=true]')?.scrollIntoView({block:'nearest'})}
function leave(){page='scp';draft=null;draw()}
function apply(){if(!cursor)return;lib.apply(cursor);applied=structuredClone(lib.lookup(cursor));leave();tell('Profile selected.')}
function begin(from){
  const r=from||catalog[0];sourceId=r.base?r.id:null;
  const base=r.base||r.id;
  draft={version:1,id:sourceId||newId(),name:sourceId?r.name:r.name+' study',base,adjustments:structuredClone(r.adjustments||defaults(base))};
  original=structuredClone(draft);tool=channel=0;page='editor';tell('');draw();
}
function newId(){return 'recipe/'+crypto.randomUUID()}
function drawEditor(){
  el('edTitle').textContent=sourceId?'Edit recipe':'New recipe';el('name').value=draft.name;
  choices(el('base'),catalog.map(r=>[r.name,r.id]),draft.base);
  const fields=available(draft.base),c=fields[tool];
  choices(el('control'),fields.map((x,i)=>[x.name,i]),tool);
  choices(el('lane'),(c?.lanes||[]).map((s,i)=>[s,i]),channel);
  el('controlLabel').hidden=el('valueLabel').hidden=el('reset').hidden=!c;
  el('laneLabel').hidden=!c?.lanes;el('copy').hidden=!sourceId;
  if(c){const v=c.lanes?draft.adjustments[c.key][channel]:draft.adjustments[c.key];el('value').min=-c.limit;el('value').max=c.limit;el('value').value=v;el('reading').value=v}
  picture(draft);
}
function setValue(v){
  const c=available(draft.base)[tool];
  if(c.lanes)draft.adjustments[c.key][channel]=v;else draft.adjustments[c.key]=v;
  el('reading').value=v;el('value').value=v;picture(draft);
}
function save(copy){
  const r=structuredClone(draft);r.name=r.name.trim();
  if(copy){r.id=newId();if(r.name===original.name)r.name=r.name.slice(0,43)+' copy'}
  lib.save(r,!!sourceId&&!copy);cursor=r.id;group='Recipes';page='browse';draw();tell('Saved to card '+lib.card+'. Select OK to use it.');
}
el('card').onchange=mount;el('open').onclick=browse;el('use').onclick=apply;el('back').onclick=leave;el('shutter').onclick=()=>{leave();tell('Returned to shooting.')};
el('edit').onclick=()=>begin(lib.lookup(cursor));el('create').onclick=()=>begin();el('cancel').onclick=()=>{page='browse';draw()};
el('name').oninput=e=>{draft.name=e.target.value};el('base').onchange=e=>{
  const base=e.target.value, next=defaults(base);
  for(const k of Object.keys(next))if(Object.hasOwn(draft.adjustments,k))next[k]=draft.adjustments[k];
  draft.base=base;draft.adjustments=next;tool=channel=0;drawEditor();
};
el('control').onchange=e=>{tool=Number(e.target.value);channel=0;drawEditor()};
el('lane').onchange=e=>{channel=Number(e.target.value);drawEditor()};
el('value').oninput=e=>setValue(+e.target.value);el('reset').onclick=()=>setValue(0);
el('revert').onclick=()=>{draft=structuredClone(original);tool=channel=0;drawEditor()};
el('editor').onsubmit=e=>{e.preventDefault();safe(()=>save(false))};el('copy').onclick=()=>safe(()=>save(true));
el('star').onclick=()=>safe(()=>{lib.favourite(cursor);draw()});
el('import').onclick=()=>el('file').click();el('file').onchange=async e=>{
  const f=e.target.files[0],token=epoch;e.target.value='';if(!f)return;
  try{if(f.size>16384)throw Error('Recipe exceeds 16 KiB.');
    const r=parseImport(await f.text());if(token!==epoch)return;
    lib.save(r);page='browse';group='Recipes';cursor=r.id;draw();tell('Recipe imported.');
  }catch(err){if(token===epoch)tell(err.message)}
};
el('export').onclick=()=>{const r=lib.lookup(cursor),url=URL.createObjectURL(new Blob([JSON.stringify(r,null,2)],{type:'application/json'}));
  const a=document.createElement('a');a.href=url;a.download=r.id.slice(7)+'.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000)};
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
