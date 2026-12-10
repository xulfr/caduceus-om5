// Host replay uses the same little-endian, path-only bytes offered to ui_draw.
function replayFrame(ctx,module){
  const size=module.frame_bytes();
  if(!size)throw Error('Invalid or oversized display list');
  const list=new DataView(module.memory.buffer,module.frame_data(),size);
  const word=p=>list.getUint16(p,true);
  let record=64;
  for(let n=0;n<word(8);n++){
    const op=list.getUint8(record), colour=list.getUint32(record+4,true);
    const ink='#'+colour.toString(16).padStart(8,'0');
    const segments=word(record+12), points=word(record+14), start=record+16;
    let cursor=start+((segments+3)&~3);
    const next=()=>{
      const x=list.getInt16(cursor,true)/4,y=word(6)-list.getInt16(cursor+2,true)/4;
      cursor+=4;
      return [x,y];
    };
    ctx.beginPath();
    for(let i=0;i<segments;i++){
      switch(list.getUint8(start+i)){
        case 0:ctx.closePath();break;
        case 2:ctx.moveTo(...next());break;
        case 4:ctx.lineTo(...next());break;
        case 10:ctx.quadraticCurveTo(...next(),...next());break;
        case 12:ctx.bezierCurveTo(...next(),...next(),...next());break;
        default:throw Error('Unknown OpenVG segment');
      }
    }
    if(op===3){
      ctx.lineWidth=list.getFloat32(record+8,true);ctx.lineCap=['butt','round','square'][list.getUint8(record+1)];
      ctx.strokeStyle=ink;ctx.stroke();
    }else{
      ctx.fillStyle=ink;ctx.fill(op===2?'evenodd':'nonzero');
    }
    record=start+((segments+3)&~3)+4*points;
    if(record!==cursor)throw Error('Display-list point count mismatch');
  }
  if(record!==size)throw Error('Display-list length mismatch');
}
