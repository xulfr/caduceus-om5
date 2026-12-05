// Browser approximation in display RGB. Always derive detail and emission from
// the same source so moving one slider cannot feed a previous preview back in.
function blurred(input,w,h,radius){
  const stride=w+1, sum=new Float64Array(stride*(h+1));
  for(let y=0;y<h;y++){
    let row=0;
    for(let x=0;x<w;x++){
      row+=input[y*w+x];sum[(y+1)*stride+x+1]=sum[y*stride+x+1]+row;
    }
  }
  const result=new Float32Array(input.length);
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){
    const l=Math.max(0,x-radius),r=Math.min(w,x+radius+1);
    const t=Math.max(0,y-radius),b=Math.min(h,y+radius+1);
    result[y*w+x]=(sum[b*stride+r]-sum[t*stride+r]-sum[b*stride+l]+sum[t*stride+l])/((r-l)*(b-t));
  }
  return result;
}
const tintWheel=Array.from({length:12},(_,i)=>[0,1,2].map(j=>Math.cos((i-2+4*j)*Math.PI/6)));
export function renderFinish(image,f){
  const {width:w,height:h,data}=image;
  const mix=f.mix,tint=f.tintStrength;
  if(![...mix,...tint,f.blacks,f.whites,f.sharpness,f.clarity,f.grain,f.bloom,f.halation].some(Boolean))return;
  const luminance=new Float32Array(w*h);
  for(let i=0;i<luminance.length;i++)luminance[i]=.299*data[i*4]+.587*data[i*4+1]+.114*data[i*4+2];
  const radius=Math.max(1,Math.round(w/110));
  const edge=f.sharpness&&blurred(luminance,w,h,1),local=f.clarity&&blurred(luminance,w,h,radius*2);
  const halo=(threshold,r)=>blurred(luminance.map(v=>Math.max(0,v-threshold)),w,h,r);
  const bloom=f.bloom&&halo(180,radius*2),halation=f.halation&&halo(240,radius);
  let seed=1;
  for(let i=0;i<luminance.length;i++){
    const v=luminance[i],y=v/255,t=Math.max(0,Math.min(1,y-f.balance*.035));
    const weights=[Math.max(0,1-2*t),1-Math.abs(2*t-1),Math.max(0,2*t-1)];
    seed=(Math.imul(seed,1664525)+1013904223)>>>0;
    const detail=(edge?(v-edge[i])*f.sharpness*.13:0)+(local?(v-local[i])*f.clarity*.15:0);
    const grain=(seed/4294967296-.5)*f.grain*4*(1-Math.abs(y-.5));
    const tone=f.blacks*3*(1-y)+f.whites*3*y+grain+detail;
    const p=i*4, rgb=[data[p],data[p+1],data[p+2]];
    for(let c=0;c<3;c++){
      const next=(c+1)%3,prev=(c+2)%3;
      const matrix=((rgb[prev]-rgb[c])*(mix[2*prev]-mix[2*prev+1])+
                    (rgb[next]-rgb[c])*(-mix[2*next]-mix[2*next+1]))/32;
      let colour=0;
      for(let b=0;b<3;b++)colour+=weights[b]*tint[b]*tintWheel[f.tintHue[b]][c];
      const light=(1-y)*((bloom?bloom[i]*f.bloom*.35:0)+(halation?halation[i]*f.halation*[2.8,.55,.12][c]:0));
      data[p+c]=rgb[c]+matrix+tone+colour*3+light;
    }
  }
}
