// Symbolic host capabilities. No firmware setting numbers or UI dependencies.
const stocks = ['Natural','i-Enhance','Vivid','Muted','Portrait','Monochrome','Custom','e-Portrait','Underwater','Color Creator'];
const filters = [['Pop Art',2],['Soft Focus',1],['Pale & Light Color',2],['Light Tone',1],['Grainy Film',2],['Pin Hole',3],['Diorama',2],['Cross Process',2],['Gentle Sepia',1],['Dramatic Tone',2],['Key Line',2],['Watercolor',2],['Vintage',3],['Partial Color',3],['Bleach Bypass',2],['Instant Film',1]];
const slug = name => name.toLowerCase().replace(/[^a-z0-9]+/g,'-');
export const catalog = [
  ...stocks.map(name => ({id:'stock/'+slug(name),name,group:'Stock'})),
  ...filters.flatMap(([family,count]) => Array.from({length:count},(_,i)=>{
    const name=count===1?family:family+' '+['I','II','III'][i];
    return {id:'art/'+slug(name),name,group:'Art'};
  }))
];
export const natural='stock/natural';
const sectors=['Yellow','Orange','Orange-red','Red','Magenta','Violet','Blue','Blue-cyan','Cyan','Green-cyan','Green','Yellow-green'];
const bands=['Shadows','Midtones','Highlights'];
export const extended=[
  {key:'mix',name:'Colour mix',limit:7,lanes:['Red hue','Red strength','Green hue','Green strength','Blue hue','Blue strength']},
  {key:'tintHue',name:'Tint colour',min:0,limit:11,lanes:bands},
  {key:'tintStrength',name:'Tint strength',min:0,limit:10,lanes:bands},
  {key:'balance',name:'Tint balance',limit:5},
  {key:'blacks',name:'Black point',limit:7},{key:'whites',name:'White point',limit:7},
  {key:'sharpness',name:'Sharpness',min:-5,limit:2},
  {key:'shading',name:'Shading',limit:5},
  {key:'grain',name:'Film grain',min:0,limit:5},
  {key:'clarity',name:'Clarity',limit:5},
  {key:'bloom',name:'Glow (bloom)',min:0,limit:5},
  {key:'halation',name:'Halation',min:0,limit:5},
  {key:'wbEnabled',name:'Apply WB shift',min:0,limit:1,initial:1}
];
// Monochrome Profile settings the camera writes natively (CADCOLOR mono recipes, core API 32). Optional, so
// monochrome recipes saved before these existed stay valid.
export const monoFilters=['None','Yellow','Orange','Red','Green','Yellow-green','Magenta','Blue','Cyan'];
export const monoTonings=['None','Sepia','Blue','Purple','Green'];
export const monoGrains=['Off','Low','Standard','High'];
export const monoExtended=[
  {key:'filter',name:'Colour filter',min:0,limit:8,names:monoFilters},
  {key:'filterLevel',name:'Filter level',min:0,limit:3,initial:2},
  {key:'toning',name:'Toning',min:0,limit:4,names:monoTonings},
  {key:'filmGrain',name:'Film grain',min:0,limit:3,names:monoGrains}
];
export const monochrome='stock/monochrome';
export const controls=[
  {key:'sat',name:'Sector saturation',limit:5,lanes:sectors},
  {key:'hue',name:'Sector hue',limit:7,lanes:sectors},
  {key:'light',name:'Sector lightness',limit:7,lanes:sectors},
  {key:'contrast',name:'Contrast',limit:2},
  ...['Shadows','Midtones','Highlights'].map(name=>({name,key:name.toLowerCase(),limit:7})),
  {key:'wb',name:'White balance shift',limit:7,lanes:['Amber / blue','Green / magenta']},...extended
];
// This E148 host fixture models Natural as the virtual colour engine's carrier.
// Other native modes remain individually selectable and shareable as named bases.
export const available=base=>base===natural?controls:base===monochrome?
  [...monoExtended,...controls.filter(c=>['contrast','shadows','midtones','highlights','sharpness','shading'].includes(c.key))]:[];
export function defaults(base){
  return Object.fromEntries(available(base).map(c=>[c.key,c.lanes?Array(c.lanes.length).fill(0):(c.initial??0)]));
}
function requireValue(ok,message){if(!ok)throw Error(message)}
function keys(obj,allowed){
  requireValue(obj && typeof obj==='object' && !Array.isArray(obj) &&
    Object.keys(obj).every(k=>allowed.includes(k)), 'Unknown or malformed field.');
}
export function validate(r){
  keys(r,['version','id','name','base','adjustments']);
  requireValue(r.version===1 && typeof r.id==='string' && /^recipe\/[a-zA-Z0-9-]{1,64}$/.test(r.id),'Unsupported recipe version or ID.');
  requireValue(typeof r.name==='string' && r.name.trim().length>0 && r.name.length<=48 && !/[\u0000-\u001f\u007f]/u.test(r.name),'Use a name of 1–48 printable characters.');
  requireValue(catalog.some(c=>c.id===r.base),'This body does not offer that base.');
  const fields=available(r.base);
  keys(r.adjustments,fields.map(c=>c.key));
  for(const c of fields){
    if((extended.includes(c)||monoExtended.includes(c)) && !Object.hasOwn(r.adjustments,c.key))continue;
    const v=r.adjustments[c.key], values=c.lanes?v:[v];
    requireValue(Array.isArray(values) && values.length===(c.lanes?.length||1) &&
      values.every(x=>Number.isInteger(x)&&x>=(c.min??-c.limit)&&x<=c.limit),'Invalid '+c.name+'.');
  }
  return r;
}
export function emptyCard(){return {version:1,recipes:[],favourites:[]}}
export function decodeCard(raw){
  if(raw===null)return emptyCard();
  requireValue(raw.length<=1024*1024,'Card index is too large.');
  const card=JSON.parse(raw);keys(card,['version','recipes','favourites']);
  requireValue(card.version===1 && Array.isArray(card.recipes)&&card.recipes.length<=512 && Array.isArray(card.favourites),'Invalid card index.');
  const ids=new Set(catalog.map(c=>c.id));
  for(const r of card.recipes){validate(r);requireValue(!ids.has(r.id),'Duplicate recipe ID.');ids.add(r.id)}
  requireValue(new Set(card.favourites).size===card.favourites.length && card.favourites.every(id=>ids.has(id)),'Invalid favourites.');
  return card;
}
export function parseImport(text){
  requireValue(text.length<=16384,'Recipe exceeds 16 KiB.');
  return validate(JSON.parse(text));
}
export class Library {
  constructor(storage){this.storage=storage;this.stockFallback=natural;this.active=natural;this.generation=0;this.data=emptyCard()}
  async mount(card){
    const gen=++this.generation;this.busy=false;
    this.card=card;this.active=this.stockFallback;this.error='';this.data=emptyCard();this.raw=null;
    if(!card)return;
    try{const raw=await this.storage.getItem('profile-studio/'+card);if(gen!==this.generation)return;this.raw=raw;this.data=decodeCard(raw)}
    catch(e){if(gen===this.generation)this.error=e.message}
  }
  get writable(){return Boolean(this.card&&!this.error)}
  get entries(){return [...this.data.recipes,...catalog]}
  lookup(id){return this.entries.find(r=>r.id===id)}
  apply(id){
    const entry=this.lookup(id);requireValue(entry,'Profile is unavailable.');
    this.active=id;
    if(!entry.base)this.stockFallback=id;
  }
  async write(edit){
    requireValue(this.writable,'Insert a valid card first.');
    requireValue(!this.busy,'A card write is in progress.');
    const gen=this.generation, key='profile-studio/'+this.card;
    this.busy=true;
    try{
      const before=await this.storage.getItem(key);
      requireValue(gen===this.generation && before===this.raw,'Card changed. Remount before saving.');
      const next=structuredClone(this.data);edit(next);
      const encoded=JSON.stringify(next);decodeCard(encoded);
      await this.storage.setItem(key,encoded);
      requireValue(gen===this.generation,'Card changed during save.');
      this.raw=encoded;this.data=next;
    }finally{if(gen===this.generation)this.busy=false}
  }
  save(recipe,replace=false){
    validate(recipe);
    return this.write(card=>{
      const i=card.recipes.findIndex(r=>r.id===recipe.id);
      requireValue(replace?i>=0:i<0,replace?'Recipe is missing.':'Recipe already exists. Use Save as New to duplicate.');
      if(replace)card.recipes[i]=structuredClone(recipe);else card.recipes.push(structuredClone(recipe));
    });
  }
  remove(id){
    return this.write(card=>{
      const i=card.recipes.findIndex(r=>r.id===id);
      requireValue(i>=0,'Only a card recipe can be deleted.');
      card.recipes.splice(i,1);
      card.favourites=card.favourites.filter(x=>x!==id);
    });
  }
  favourite(id){
    requireValue(this.lookup(id),'Profile unavailable.');
    return this.write(card=>{card.favourites=card.favourites.includes(id)?card.favourites.filter(x=>x!==id):[...card.favourites,id]});
  }
}
