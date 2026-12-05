function editorCanvas(getContext,getMemory){
const decoder=new TextDecoder();
function path(seg,xy,n,rgba,bits){
 const ops=new Uint8Array(getMemory().buffer,seg,n), points=new Int16Array(getMemory().buffer,xy);
 const ink='#'+(rgba>>>0).toString(16).padStart(8,'0');
 const ctx=getContext();
 ctx.beginPath();
 for(let i=0,k=0;i<n;i++){
   if(ops[i]===0){ctx.closePath();continue}
   const x=points[k++]/4, y=256-points[k++]/4;
   if(ops[i]===2)ctx.moveTo(x,y);else ctx.lineTo(x,y);
 }
 if(!bits){ctx.fillStyle=ink;ctx.fill();return}
 ctx.lineWidth=bits/4;ctx.lineJoin='round';ctx.strokeStyle=ink;ctx.stroke();
}
function text(x,y,size,rgba,p){
 const ctx=getContext();
 const data=new Uint8Array(getMemory().buffer);
 const label=decoder.decode(data.subarray(p,data.indexOf(0,p)));
 ctx.textAlign='left';
 ctx.font='600 '+Math.round(size*1.35)+'px system-ui,sans-serif';
 ctx.fillStyle='#'+(rgba>>>0).toString(16).padStart(8,'0');
 ctx.fillText(label,x,y);
}
return {path,text};
}
