import fs from 'node:fs';
import path from 'node:path';
// node stock.mjs OM_EMU OUT: the camera's own colour tables for a Colour Profile, from the firmware's own builders in
// OM-Emu, as ISPB blocks in OUT. OM's data: keep them out of the repository
const [emu,out]=process.argv.slice(2,4).map((p)=>path.resolve(p));
const { openSession } = await import(path.join(emu,'emu/host/session.mjs'));
fs.mkdirSync(out,{recursive:true}); process.chdir(emu);
const s = await openSession({ model:'E148', out, goOn:true });
const step=(t)=>{const r=s.step(t); if(!r.ok) throw new Error(t.slice(0,90)+': '+JSON.stringify(r).slice(0,700)); return r;};
const hex=(a)=>'0x'+(a>>>0).toString(16);
const mem=(a,n)=>{step(`dump:${hex(a)}:${n}:m.bin`);return fs.readFileSync(out+'/m.bin');};
const wr=(a,b)=>{for(let i=0;i<b.length;i+=1024)step(`write:${hex(a+i)}=${Buffer.from(b.subarray(i,i+1024)).toString('hex')}`);};
step('wait:1500');
const W=0xa3e00000, CTX=W, B=W+0x80, S=B+0x760, T=S+0xe60;
const same=(b,i)=>{};
function tables(k){
  const w=Buffer.alloc(0x80+0x760+0xe60+0x40);
  const bo=0x80;
  w.writeUInt32LE(B,4);w.writeUInt32LE(S,12);w.writeUInt32LE(k.mode,52);w.writeUInt32LE(0xffffffff,60);
  w.writeUInt16LE(k.mode,bo+10);w.writeUInt16LE(0x101,bo+0x1c);w[bo+0x30]=4;w.writeUInt16LE(200,bo+0x64a);w.writeInt8(k.contrast||0,bo+1796);
  (k.sat||[]).forEach((v,i)=>w.writeInt8(v,bo+0x718+i));
  wr(W,w);
  if(k.h||k.m||k.s){
    const t=Buffer.alloc(32);t.writeInt16LE(k.h||0,4);t.writeInt16LE(k.s||0,6);t.writeInt16LE(k.m||0,8);wr(T,t);
    step(`call:0x60385c47:a0=${hex(T)},a1=${hex(T+16)},frame=0x0/16`);
    const p=Buffer.alloc(4);p.writeUInt32LE(T+16);wr(B+0x5e8,p);
  }
  step(`call:0x603e644a:a0=${hex(B)},d0=${hex(T+32)},a1=${hex(T+36)},d1=${hex(T+40)},frame=0xf0/28`);
  step(`call:0x603e6f79:a0=${hex(B)},a1=${hex(T+44)},d0=${hex(T+46)},frame=0xf0/24`);
  step(`call:0x603e7e29:a0=${hex(CTX)},frame=0xf0/20`);
  step(`call:0x603e863e:a0=${hex(CTX)},frame=0xf0/32`);
  const t=mem(T+32,16), g=[0,4,8].map(o=>t.readUInt32LE(o)), kb=t.readUInt16LE(12), kr=t.readUInt16LE(14);
  const o=Buffer.alloc(5064), SS=mem(S,0xe60);
  o.writeUInt16LE(1,0);o.writeUInt16LE(31,2);o.writeUInt16LE(2,4);
  for(let i=0;i<3;i++)o.writeInt16LE(128,8+8*i);
  o.writeUInt16LE(144*kb>>8,28);o.writeUInt16LE(182*kr>>8,30);
  g.forEach((p,c)=>mem(p,512).copy(o,32+512*c));
  const tp=SS.readUInt32LE(2608), fl=SS.readUInt32LE(4);
  if(fl&0x100||!tp){for(let i=0;i<256;i++)o.writeUInt16LE(Math.floor((i*1023+127)/255),1568+2*i);}else mem(tp,512).copy(o,1568);
  o.writeUInt16LE(SS.readUInt32LE(976)&0xfff,2080);SS.copy(o,2088,688,688+288);
  const src=[[0,1,1,0,2],[2,4,1,5,1],[3,5,0,3,-1],[6,7,0,6,-1],[8,9,0,4,-1]];
  const q14=(w)=>{const v=w>>>8&127;return (v-(v&64?128:0))*256;};
  for(const [l0,l1,wide,lo,hi] of src)[l0,l1].forEach((l,j)=>{const p=SS.readUInt32LE(3124+4*l),m=mem(p,wide?384:192);
    for(let n=0;n<96;n++){const w=wide?m.readUInt32LE(4*n):m.readUInt16LE(2*n),q=2376+224*(6*j+(n/16|0))+2*(n%16);
      o.writeInt16LE(Math.max(-16384,Math.min(16383,q14(w))),q+32*lo);if(hi>=0)o.writeInt16LE(q14(w>>>16),q+32*hi);}});
  return {o,kb,kr,g:g.map(hex),tp:hex(tp)};
}
const sv=(n,k)=>{const r=tables(k);fs.writeFileSync(`${out}/${n}.ispb`,r.o);console.log(n,r.kb,r.kr,r.g.join(),r.tp,hex(r.o.readUInt16LE(2080)));};





sv('natural',{mode:2});sv('cp',{mode:11});
for(let v=-5;v<=5;v++)sv('cp_sat'+v,{mode:11,sat:Array(12).fill(v)});
for(const c of [-2,-1,1,2])sv('cp_con'+c,{mode:11,contrast:c});
for(const a of ['h','m','s'])for(let v=-7;v<=7;v++)if(v)sv(`cp_${a}${v}`,{mode:11,[a]:v});
sv('cp_mix',{mode:11,contrast:1,h:-4,m:3,s:5});
process.exit(0);
