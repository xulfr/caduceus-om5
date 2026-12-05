// Browser profile adapter. Each slot owns a draft copy of its resolved recipe.
const editor = document.querySelector('#editor');
const field = id => document.getElementById(id);
const graph = field('instrument'), graphCtx = graph.getContext('2d');
const sectors = ['Yellow','Orange','Orange-red','Red','Magenta','Violet','Blue','Blue-cyan','Cyan','Green-cyan','Green','Yellow-green'];
const bands = ['Shadows','Midtones','Highlights'], channels = ['Red','Green','Blue'];
const filters = ['None','Yellow','Orange','Red','Magenta','Blue','Cyan','Green','Yellow-green'];
const swatches = ['#82877f','#d9c856','#de924c','#cf6559','#b76997','#788ad1','#6fb7ba','#7aa67d','#abb772'];
const grains = ['Off','Low','Standard','High'], tones = ['Neutral','Warm','Cool'];
const tabNames = ['Colour wheel','Tone curve','RGB curve','Colour mix','Split toning','White balance','Shading','Sharpness','Contrast','Colour filter','Film grain','Toning'];
const saved = new Map();
let draft, base, slot, tab, dim, channel;
const editable = () => !editor.hidden;

function options(id, labels, value) {
  const select=field(id);
  select.replaceChildren(...labels.map((label,i)=>new Option(label,i)));
  select.value=value;
  select.parentElement.hidden=labels.length<2;
}
function startEditor() {
  slot=camera.picture_mode();
  if(camera.screen()!==0 || slot<1 || slot>6)return;
  base=new Int8Array(80);
  const ptr=camera.recipe();
  if(ptr){
    base.set(new Int8Array(camera.memory.buffer,ptr,47));
    if(!base[36])base[37]=base[38]=0;
  }
  draft=(saved.get(slot)||base).slice();
  const tabs=slot<=3?[0,1,2,3,4,5,6,7,8]:[9,1,10,11,6,7,8];
  field('tool').replaceChildren(...tabs.map(i=>new Option(tabNames[i],i)));
  tab=tabs[0]; dim=channel=0;
  field('profile-title').textContent=modes[slot];
  field('camera-view').hidden=true; editor.hidden=false;
  updateEditor();field('tool').focus();
}
function finishEditor(save) {
  if(save){
    saved.set(slot,draft.slice());
    camera.mark_modified(draft.some((v,i)=>i!==36 && v!==base[i]));
  }
  draft=null;editor.hidden=true;field('camera-view').hidden=false;
  render();field('edit-profile').focus();
}
// Return the selected field and its bounds alongside the renderer's active axis.
function parameter() {
  let axes=[], lanes=[], index, min=-7,max=7, kind, axis=0, selected=channel, names;
  switch(tab){
    case 0:
      axes=['Saturation','Hue','Lightness']; lanes=sectors;
      index=[24,0,12][dim]+channel;axis=dim;kind=0;
      if(dim===0){min=-5;max=5}break;
    case 1: case 2:
      axes=tab===2?bands:[...bands,'Black point','White point'];lanes=tab===2?channels:[];kind=1;
      selected=tab===2?channel+1:0; index=tab===2?47+3*channel+dim:dim<3?44+dim:71+(dim-3);break;
    case 3:
      axes=['Hue','Strength'];lanes=channels;kind=2;index=56+3*dim+channel;break;
    case 4:
      axes=['Shadow hue','Shadow strength','Highlight hue','Highlight strength','Balance'];
      index=[62,64,63,65,66][dim]; kind=3;axis=Math.floor(dim/2);
      min=dim===4?-5:0;max=dim===4?5:dim%2?10:11;
      if(dim===0||dim===2)names=sectors;break;
    case 5:
      axes=['Amber / blue','Green / magenta'];kind=4;index=37+dim;break;
    case 6: case 7: case 8:
      index=49-tab;kind=tab-1;max=tab===6?5:2;min=-max;break;
    case 9:
      axes=['Filter','Level'];index=67+dim;min=0;max=dim?3:8;
      if(!dim)names=filters;break;
    case 10: index=69;min=0;max=3;names=grains;break;
    case 11: index=70;min=0;max=2;names=tones;break;
  }
  return {axes,lanes,index,min,max,kind,axis,selected,names};
}
function drawMono(){
  const c=graphCtx;
  c.fillStyle='#171c19';c.fillRect(0,0,256,256);
  c.textAlign='center';
  if(tab===9){
    for(let i=1;i<=8;i++){
      const a=(i-1)*Math.PI/4,x=128+73*Math.sin(a),y=113-73*Math.cos(a);
      c.beginPath();c.arc(x,y,draft[67]===i?14:10,0,2*Math.PI);
      c.fillStyle=swatches[i];c.fill();
      if(draft[67]===i){c.strokeStyle='#fff5de';c.lineWidth=3;c.stroke()}
    }
    c.fillStyle=swatches[draft[67]];c.fillRect(110,95,36,36);
    for(let level=0;level<4;level++){
      c.fillStyle=level<=draft[68]?'#e1dac9':'#424840';
      c.fillRect(98+level*16,229,11,3);
    }
  }else{
    const colours=tab===11?[['#242824','#ccd0c9'],['#383029','#e5cfae'],['#252e36','#c2d1e1']][draft[70]]:['#222622','#d7dbd2'];
    const ramp=c.createLinearGradient(22,0,234,0);
    colours.forEach((v,i)=>ramp.addColorStop(i,v));c.fillStyle=ramp;c.fillRect(22,62,212,102);
    if(tab===10){
      let seed=17;
      for(let i=0;i<draft[69]*1100;i++){
        seed=(Math.imul(1664525,seed)+1013904223)>>>0;
        c.fillStyle=seed&256?'#ffffff47':'#00000052';
        c.fillRect(22+seed%212,62+(seed>>>16)%102,1,1);
      }
    }
  }
  c.fillStyle='#eeeade';c.font='600 22px system-ui';c.fillText(tab===9?filters[draft[67]]:tab===10?grains[draft[69]]:tones[draft[70]],128,211);
}
function updateEditor(){
  const p=parameter();
  options('axis',p.axes,dim);options('channel',p.lanes,channel);
  const slider=field('adjust'), v=draft[p.index];
  slider.min=p.min;slider.max=p.max;slider.value=v;
  field('param-label').textContent=p.axes[dim]||tabNames[tab];
  field('reading').textContent=p.names?p.names[v]:String(v>0?'+'+v:v);
  slider.setAttribute('aria-valuetext',field('reading').textContent);
  graph.setAttribute('aria-label',tabNames[tab]);
  graphCtx.setTransform(2,0,0,2,0,0);graphCtx.clearRect(0,0,256,256);
  if(p.kind===undefined)drawMono();
  else{
    new Int8Array(camera.memory.buffer,camera.editor_settings(),80).set(draft);
    camera.render_profile(p.kind,p.axis,p.selected,base[p.index]);
  }
}
field('tool').onchange=e=>{tab=Number(e.target.value);dim=channel=0;updateEditor()};
field('axis').onchange=e=>{dim=Number(e.target.value);updateEditor()};
field('channel').onchange=e=>{channel=Number(e.target.value);updateEditor()};
field('adjust').oninput=e=>{draft[parameter().index]=Number(e.target.value);updateEditor()};
field('reset-field').onclick=()=>{const i=parameter().index;draft[i]=base[i];updateEditor()};
field('save-profile').onclick=()=>finishEditor(true);
field('discard-profile').onclick=()=>finishEditor(false);
field('shoot-profile').onclick=()=>{finishEditor(false);input(4)};
field('edit-profile').onclick=startEditor;
