// Recipe mixing: A and B into a new, independent draft, as CADCOLOR's recipemix.c does on the camera (the same rules,
// checked against the same vectors: omkit/modules/cadcolor/tests/mix_vectors.h). Colour recipes on the Natural carrier
// only: a monochrome recipe's filter and toning are discrete, an ART or stock base has no common carrier here.
import {natural,controls,defaults,validate,kelvin,kelvinStep} from './model.mjs';

export const MIX_MAX=100;
// a + (b - a) * w / 100: the change from A rounded half away from zero, then held in lo..hi
export function mixValue(a,b,w,lo,hi){
  const d=(b-a)*w, q=Math.trunc((d>=0?d+MIX_MAX/2:d-MIX_MAX/2)/MIX_MAX), v=a+q;
  return Math.min(hi,Math.max(lo,v));
}
const turn=(a,b)=>{const d=(((b-a)%12)+12)%12;return d>6?d-12:d};
// One tint: the colour along the shorter way round (six steps: clockwise) when both are on; an off tint's colour is ignored
export function mixTint(ca,sa,cb,sb,w){
  const c=sa&&sb?(((ca+mixValue(0,turn(ca,cb),w,-6,6))%12)+12)%12:sb?cb:ca;
  return [c,mixValue(sa,sb,w,0,10)];
}
// One effect [strength 0..5, radius, threshold]: on or off as the larger share (B's when w > 50) has it; on, the
// strengths blended (off counts as 0), at least 1; radius and threshold blend when both are on, else the one on's
export function mixEffect(a,b,w){
  const on=(w>MIX_MAX/2?b[0]:a[0])>0,s=mixValue(a[0],b[0],w,0,5);
  return [on?Math.max(1,s):0,...[1,2].map(i=>a[0]&&!b[0]?a[i]:b[0]&&!a[0]?b[i]:mixValue(a[i],b[i],w,-2,2))];
}
// The WB mode (0 camera's, 1 Auto, 2 Daylight, 3 Shade, 4 Cloudy, 5 Kelvin) and Kelvin step: the larger share's, except
// two different modes with a temperature (or two Kelvins) give Kelvin, the temperatures blended and held to a step
export const wbKelvinOf=(mode,step)=>mode===5?kelvin(step):[0,0,5300,7500,6000][mode];
export function mixWb(ma,ka,mb,kb,w){
  const ta=wbKelvinOf(ma,ka),tb=wbKelvinOf(mb,kb);
  if(w>0&&w<MIX_MAX&&ta&&tb&&(ma!==mb||(ma===5&&ka!==kb)))return [5,kelvinStep(mixValue(ta,tb,w,2000,14000))];
  return w>MIX_MAX/2?[mb,kb]:[ma,ka];
}
const effects=[['halation','halationRadius','halationThreshold'],['bloom','bloomRadius','bloomThreshold']];
const special=new Set(['tintHue','tintStrength','wbEnabled','wb','wbMode','wbKelvin',...effects.flat()]);
// The adjustments of two Natural-carrier recipes at B's share w (0..100); w 0 is A's exactly, w 100 B's
export function mixAdjustments(A,B,w){
  if(!Number.isInteger(w)||w<0||w>MIX_MAX)throw Error('Mix share 0–100.');
  const a={...defaults(natural),...A}, b={...defaults(natural),...B};
  if(w===0||w===MIX_MAX)return structuredClone(w?b:a);
  const out={};
  for(const c of controls){
    if(special.has(c.key))continue;
    const lo=c.min??-c.limit, hi=c.limit;
    out[c.key]=c.lanes?a[c.key].map((x,i)=>mixValue(x,b[c.key][i],w,lo,hi)):mixValue(a[c.key],b[c.key],w,lo,hi);
  }
  out.wbEnabled=a.wbEnabled||b.wbEnabled?1:0;
  const on=a.wbEnabled||b.wbEnabled;     // neither: off, the stored values blend as they are
  out.wb=[0,1].map(i=>mixValue(a.wbEnabled||!on?a.wb[i]:0,b.wbEnabled||!on?b.wb[i]:0,w,-7,7));
  for(const keys of effects){
    const m=mixEffect(keys.map(k=>a[k]),keys.map(k=>b[k]),w);
    keys.forEach((k,i)=>{out[k]=m[i]});
  }
  [out.wbMode,out.wbKelvin]=mixWb(a.wbMode,a.wbKelvin,b.wbMode,b.wbKelvin,w);
  out.tintHue=[];out.tintStrength=[];
  for(let i=0;i<3;i++){
    const [c,s]=mixTint(a.tintHue[i],a.tintStrength[i],b.tintHue[i],b.tintStrength[i],w);
    out.tintHue.push(c);out.tintStrength.push(s);
  }
  return out;
}
// A new recipe from two library recipes; the sources are copied, never referenced (deleting one later changes nothing)
export function mixRecipes(A,B,w,{id,name}){
  validate(A);validate(B);
  if(A.base!==natural||B.base!==natural)throw Error('Mix needs two colour recipes on the Natural carrier.');
  return validate({version:1,id,name,base:natural,adjustments:mixAdjustments(A.adjustments,B.adjustments,w)});
}
