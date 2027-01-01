// The page in one file: node build.cjs NOW.wasm BEFORE.wasm PHOTO.jpg OUT.html SAVED1.jpg SAVED2.jpg (build.sh; docs/STUDIO-NAVIGATION-2.md)
const fs=require('fs'),z=require('zlib'),[, ,now,before,photo,out,f0,f1]=process.argv;
const b64=f=>fs.readFileSync(f).toString('base64'),gz=f=>z.gzipSync(fs.readFileSync(f),{level:9}).toString('base64');
fs.writeFileSync(out,fs.readFileSync(__dirname+'/studio.html','utf8')
  .replace('@PLAYER@',()=>fs.readFileSync(__dirname+'/../../shelf/editor-canvas.js','utf8').split('\n//')[0].split(/\nfunction (?!replayFrame)/)[0])
  .replace('@PHOTO@',()=>fs.readFileSync(photo).toString('base64'))
  .replace('@F0@',()=>b64(f0)).replace('@F1@',()=>b64(f1))
  .replace('@NOW@',()=>gz(now)).replace('@BEFORE@',()=>gz(before)));
