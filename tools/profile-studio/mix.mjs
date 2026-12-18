// Recipe mixing: A and B into a new, independent draft, as CADCOLOR's recipemix.c does on the camera (the same rules,
// checked against the same vectors: omkit/modules/cadcolor/tests/mix_vectors.h). Two colour recipes on the Natural
// carrier, or two monochrome recipes (mono.c mono_mix); an ART or stock base has no common carrier here.
import {natural,monochrome,controls,defaults,validate,kelvin,kelvinStep,validCurve,curvePoints} from './model.mjs';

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
const gndShape=[['gndLine',-10,10],['gndEdge',0,2],['gndTilt',-9,9]];
const special=new Set(['base','base2','baseMix','grainType','tintHue','tintStrength','wbEnabled','wb','wbMode','wbKelvin',...effects.flat(),...gndShape.map(g=>g[0])]);
// R5-25, the camera base (CADCOLOR recipemix.c mix_base): each recipe gives each mode a share in tens (base 10 - mix,
// base2 mix); the blend's shares are A's x (100 - w) + B's x w; the two largest stay (a tie: the lower mode first), the
// second's share of the two rounded to tens (0: none). Returns [base, base2, baseMix]
export function mixBase(a,b,w){
  if(w<=0)return a.slice();
  if(w>=MIX_MAX)return b.slice();
  const share=(x,m)=>(x[0]===m?10-x[2]:0)+(x[1]===m?x[2]:0);
  const s=[0,1,2,3].map(m=>(MIX_MAX-w)*share(a,m)+w*share(b,m));
  let first=0,second=-1;
  for(let m=1;m<4;m++)if(s[m]>s[first])first=m;
  for(let m=0;m<4;m++)if(m!==first&&s[m]&&(second<0||s[m]>s[second]))second=m;
  if(second<0)return [first,0,0];
  const mix=Math.floor((20*s[second]+s[first]+s[second])/(2*(s[first]+s[second])));
  return mix?[first,second,mix]:[first,0,0];
}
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
  // The graduated ND's line, edge and tilt: those of the recipe with the ND on; both on, blended
  for(const [k,lo,hi] of gndShape)out[k]=!b.gnd?a[k]:!a.gnd?b[k]:mixValue(a[k],b[k],w,lo,hi);
  // The grain type, a choice (CADCOLOR recipe_mix): the recipe with grain's; both with, the larger share's (a tie: A)
  out.grainType=!b.grain?a.grainType:!a.grain?b.grainType:w>MIX_MAX/2?b.grainType:a.grainType;
  [out.base,out.base2,out.baseMix]=mixBase([a.base??0,a.base2??0,a.baseMix??0],[b.base??0,b.base2??0,b.baseMix??0],w);
  [out.wbMode,out.wbKelvin]=mixWb(a.wbMode,a.wbKelvin,b.wbMode,b.wbKelvin,w);
  if(a.curve?.length||b.curve?.length){const c=rcMix(a.curve,b.curve,w);if(c.length)out.curve=c;}
  out.tintHue=[];out.tintStrength=[];
  for(let i=0;i<3;i++){
    const [c,s]=mixTint(a.tintHue[i],a.tintStrength[i],b.tintHue[i],b.tintStrength[i],w);
    out.tintHue.push(c);out.tintStrength.push(s);
  }
  return out;
}
// A new recipe from two library recipes; the sources are copied, never referenced (deleting one later changes nothing)
// A monochrome recipe's ten camera settings in mono.c's order (enum mono_control) with its ranges there. The filter, its
// level and the toning are taken whole from the larger share (B's when w > 50, a tie A's); the rest blend by share
export const monoMixKeys=['filter','filterLevel','toning','filmGrain','contrast','sharpness','shading','highlights',
  'midtones','shadows'];
const monoLo=[0,0,0,0,-2,-2,-5,-7,-7,-7],monoHi=[8,3,4,3,2,2,5,7,7,7];
export function mixMono(a,b,w){
  const larger=w>MIX_MAX/2?b:a;
  return monoMixKeys.map((k,c)=>c<3?larger[c]:mixValue(a[c],b[c],w,monoLo[c],monoHi[c]));
}
export function mixRecipes(A,B,w,{id,name}){
  validate(A);validate(B);
  if(A.base===monochrome&&B.base===monochrome){
    const at=r=>{const d={...defaults(monochrome),...r.adjustments};return monoMixKeys.map(k=>d[k]??0)};
    const m=mixMono(at(A),at(B),w),adjustments={...defaults(monochrome),...A.adjustments};
    monoMixKeys.forEach((k,c)=>{adjustments[k]=m[c]});
    return validate({version:1,id,name,base:monochrome,adjustments});
  }
  if(A.base!==natural||B.base!==natural)throw Error('Mix needs two colour recipes on the Natural carrier, or two monochrome recipes.');
  return validate({version:1,id,name,base:natural,adjustments:mixAdjustments(A.adjustments,B.adjustments,w)});
}
// The freeform tone curve (recipemix.h struct rx_curve): a flat [in, out, ...] list of 0 or 2..8 points on Y, 0..255,
// in strictly rising. The same integer steps as recipemix.c (slopes in Q8 of 10-bit units, the Hermite basis in Q12,
// every division truncated towards zero), checked against the same vectors
export const RC_POINTS=curvePoints;
const div=(a,b)=>Math.trunc(a/b);
export const rcLin=v=>div(v*1023+127,255);
export const rcCheck=validCurve;
export function rcEval(c=[],x){
  const n=c.length/2,X=i=>rcLin(c[2*i]),Y=i=>rcLin(c[2*i+1]);
  if(n<2)return x;
  if(x<=X(0))return Y(0);
  if(x>=X(n-1))return Y(n-1);
  const d=Array.from({length:n-1},(_,k)=>div((Y(k+1)-Y(k))*256,X(k+1)-X(k)));
  let k=0;while(x>=X(k+1))k++;
  const h=X(k+1)-X(k);
  const tangent=i=>{
    if(i===0||i===n-1)return d[i===0?0:n-2];
    if((d[i-1]<0)!==(d[i]<0)||!d[i-1]||!d[i])return 0;
    const lim=3*Math.min(Math.abs(d[i-1]),Math.abs(d[i]));
    return Math.max(-lim,Math.min(lim,div(d[i-1]+d[i],2)));
  };
  const m0=div(h*tangent(k),256),m1=div(h*tangent(k+1),256);
  const t=div((x-X(k))*4096,h),t2=div(t*t,4096),t3=div(t2*t,4096),dy=Y(k+1)-Y(k),a=dy*(x-X(k));
  const y=Y(k)+div(div(a,h)*4096+div((a%h)*4096,h)+(3*t2-2*t3-t)*dy+(t3-2*t2+t)*m0+(t3-t2)*m1,4096);
  return Math.max(0,Math.min(1023,y));
}
export const rcIdentity=(c=[])=>c.length<4||Array.from({length:256},(_,v)=>v).every(v=>rcEval(c,rcLin(v))===rcLin(v));
// A and B at B's share w: the points at the union of their inputs (more than 8: the larger share's inputs, or the
// other's when it has none), each output both curves there blended in 10 bits; a result that changes nothing is none
export function rcMix(a=[],b=[],w){
  if(w<=0)return [...a];
  if(w>=MIX_MAX)return [...b];
  let xs=[...new Set([...a.filter((_,i)=>i%2===0),...b.filter((_,i)=>i%2===0)])].sort((p,q)=>p-q);
  if(xs.length>RC_POINTS){
    const big=w>MIX_MAX/2?b:a,keep=big.length?big:(w>MIX_MAX/2?a:b);
    xs=keep.filter((_,i)=>i%2===0);
  }
  const out=xs.flatMap(x=>[x,div(mixValue(rcEval(a,rcLin(x)),rcEval(b,rcLin(x)),w,0,1023)*255+511,1023)]);
  return rcIdentity(out)?[]:out;
}
