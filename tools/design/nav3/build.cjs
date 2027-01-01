// The prototype in one file: node build.cjs PARTS.json FONT.woff PHOTO.jpg OUT.html (docs/STUDIO-NAVIGATION-2.md)
const fs=require('fs'),z=require('zlib'),[, ,parts,font,photo,out]=process.argv,b=f=>fs.readFileSync(f).toString('base64');
JSON.parse(fs.readFileSync(parts));
fs.writeFileSync(out,fs.readFileSync(__dirname+'/page.html','utf8').replace('@FONT@',()=>b(font)).replace('@PHOTO@',()=>b(photo)).replace('@PARTS@',()=>z.gzipSync(fs.readFileSync(parts),{level:9}).toString('base64')));
