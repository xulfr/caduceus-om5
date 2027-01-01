// looklab/presets.js: OMKit's film presets for LookLab, packed (filmpack.js) with their names and colours from Studio's list (film.c) and
// their slider values (filmfit_data.h). Run it again when OMKit's films or those two change:
//     node tools/mkpresets.cjs FILMLOOK      (the folder of a built card, omkit3/build.py)
const fs = require('node:fs'), path = require('node:path'), root = path.join(__dirname, '..'), lab = (f) => require(path.join(root, 'looklab', f));
const I = lab('isp.js'), pack = lab('filmpack.js'), C = lab('photocode.js'), src = (f) => fs.readFileSync(path.join(root, 'omkit3/modules/cadcolor', f), 'latin1');
const values = {};
for (const m of src('filmfit_data.h').matchAll(/^\{"(\w+)", \{([\s\S]*?)\}\}\},$/gm)) {
  const v = m[2].match(/-?\d+/g).map(Number), cut = (n) => v.splice(0, n), [parts, sat] = cut(2);
  values[m[1]] = { parts, sat, mix: cut(6), hue: cut(12), light: cut(12), cell: cut(12), bw: cut(2), rgb: cut(15), curve: cut(8) };
}
const out = [...src('film.c').matchAll(/^ {4}\{"(\w+)", "([^"]+)", 0x(\w+)u, ([01])\},$/gm)].map(([, stem, name, rgb, mono]) => {
  const { block } = I.readFile(fs.readFileSync(path.join(process.argv[2], `${stem}.ISP`)));
  return `  '${stem} ${pack.line({ name, block, sliders: values[stem] || null, mono: mono === '1', rgb: parseInt(rgb, 16) })}',`;
});
if (out.length !== 32 || Object.keys(values).length !== 31) throw new Error('not the 32 films');
fs.writeFileSync(path.join(root, 'looklab/presets.js'), `// OMKit's film presets (necrostaz/omkit, resources/modules/filmlook/presets, CC BY 4.0, Copyright 2026 The OMKit Authors), their colour
// tables packed without loss, with Studio's names and slider values. Made by tools/mkpresets.cjs. Film names describe a look and are
// trademarks of their owners, who have no part in this.
'use strict';
const PRESETS = [
${out.join('\n')}
];
if (typeof module !== 'undefined') module.exports = PRESETS;
`);
