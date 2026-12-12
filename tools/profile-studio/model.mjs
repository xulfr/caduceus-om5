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
// R5-25: the camera bases a Colour Profile's recipe may sit on (CADCOLOR rx_base_names)
export const baseNames=['Natural','Vivid','Muted','Portrait'];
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
  {key:'wbEnabled',name:'Apply WB shift',min:0,limit:1,initial:1},
  // Recipe format v2 (CADCOLOR's recipemix.h x[]): radius and threshold of each effect (0: the film look's default),
  // the WB mode and Kelvin mode's temperature as the camera's step from 5400 K. Saved in the camera's copy library;
  // the effects render with the film look only and the mode is not yet written to the camera
  {key:'bloomRadius',name:'Glow radius',limit:2},{key:'bloomThreshold',name:'Glow threshold',limit:2},
  {key:'halationRadius',name:'Halation radius',limit:2},{key:'halationThreshold',name:'Halation threshold',limit:2},
  {key:'wbMode',name:'WB mode',min:0,limit:5,names:['Camera’s','Auto','Daylight','Shade','Cloudy','Kelvin']},
  {key:'wbKelvin',name:'Kelvin',min:-35,limit:20},
  // Grain's colour noise 0..3 (none, low, medium, high). Kept in the format; the camera no longer uses it (owner, round
  // 22: film grain on colour profiles, not colour noise) and its Studio has no control for it
  {key:'grainColour',name:'Grain colour (not used)',min:0,limit:3},
  // Graduated ND (core API 42): stops, + the top darker, - the bottom; the line as 5 % steps from the middle; the edge
  // (soft, medium, hard); the tilt in 10 degree steps. Colour Creator's stills on the camera; not rendered here
  {key:'gnd',name:'Graduated ND',limit:3},{key:'gndLine',name:'ND line',limit:10},
  {key:'gndEdge',name:'ND edge',min:0,limit:2,names:['Soft','Medium','Hard']},{key:'gndTilt',name:'ND tilt',limit:9},
  // Grain type (round 21): OMKit's grain tile, CADCOLOR's rx_grain_names order (0 Classic 400: also before it)
  {key:'grainType',name:'Grain type',min:0,limit:10,names:['Classic 400','Tabular 400','Cine 250D','Fine 100','Color 400',
    'Dye 160','Lab scan 400','Push 1600','Half frame','Cloud 200','Cine 500T']},
  // Camera base (R5-25): the camera's picture mode under a Colour Profile's recipe, its tone and saturation read from
  // the camera on the camera (core API 45); a second one mixed in by tens. Not rendered here
  {key:'base',name:'Camera base',min:0,limit:3,names:baseNames},
  {key:'base2',name:'Mix in base',min:0,limit:3,names:baseNames},
  {key:'baseMix',name:'Mix in share (x 10 %)',min:0,limit:10}
];
// The camera's Kelvin steps (setting 1632): wbKelvin -35..20 is kelvinSteps[wbKelvin+35]
export const kelvinSteps=[2000,2050,2100,2150,2200,2250,2300,2350,2400,2450,2500,2550,2600,2650,2700,2750,2800,2900,3000,
  3100,3200,3300,3400,3500,3600,3700,3800,3900,4000,4200,4400,4600,4800,5000,5200,5400,5600,5800,6000,6200,6400,6600,
  6800,7000,7400,7800,8200,8600,9000,9400,9800,10000,11000,12000,13000,14000];
export const kelvin=step=>kelvinSteps[Math.min(20,Math.max(-35,step))+35];
// The nearest step to a temperature (a tie: the lower)
export const kelvinStep=k=>kelvinSteps.reduce((best,v,i)=>Math.abs(k-v)<Math.abs(k-kelvinSteps[best])?i:best,0)-35;
// Format v2 fields in the archive's order (recipemix.h RX_*)
export const formatV2=['wbMode','wbKelvin','halation','halationRadius','halationThreshold','bloom','bloomRadius','bloomThreshold',
  'grain','grainColour','clarity','shading','gnd','gndLine','gndEdge','gndTilt','grainType','base','base2','baseMix'];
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
  keys(r.adjustments,[...fields.map(c=>c.key),...(r.base===natural?['curve']:[])]);
  if(Object.hasOwn(r.adjustments,'curve'))requireValue(validCurve(r.adjustments.curve),'Invalid tone curve.');
  for(const c of fields){
    if((extended.includes(c)||monoExtended.includes(c)) && !Object.hasOwn(r.adjustments,c.key))continue;
    const v=r.adjustments[c.key], values=c.lanes?v:[v];
    requireValue(Array.isArray(values) && values.length===(c.lanes?.length||1) &&
      values.every(x=>Number.isInteger(x)&&x>=(c.min??-c.limit)&&x<=c.limit),'Invalid '+c.name+'.');
  }
  return r;
}
// The freeform tone curve (CADCOLOR's recipemix.h struct rx_curve; mix.mjs reads it): [in, out, ...] for 2..8 points on
// Y, 0..255, in strictly rising; [] or absent - none, the camera's tone as it is
export const curvePoints=8;
export function validCurve(c){
  if(!Array.isArray(c))return false;
  if(!c.length)return true;
  if(c.length%2||c.length<4||c.length>2*curvePoints||!c.every(v=>Number.isInteger(v)&&v>=0&&v<=255))return false;
  return c.every((v,i)=>i%2||i<2||v>c[i-2]);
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
