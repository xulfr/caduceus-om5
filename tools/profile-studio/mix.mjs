// Recipe mixing: A and B into a new, independent draft, as CADCOLOR's recipemix.c does on the camera (the same rules,
// checked against the same vectors: omkit/modules/cadcolor/tests/mix_vectors.h). Colour recipes on the Natural carrier
// only: a monochrome recipe's filter and toning are discrete, an ART or stock base has no common carrier here.
import {natural,controls,defaults,validate} from './model.mjs';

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
const special=new Set(['tintHue','tintStrength','wbEnabled','wb']);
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
