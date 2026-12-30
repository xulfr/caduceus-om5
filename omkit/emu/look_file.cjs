// look_file.cjs om3|ep7|recipes FOLDER: the first looks of LookLab's library as FILMS.BIN, LOOKS.BIN or RECIPES.TXT (its 4th on the film preset GOLD), for run_strip.py's "looks"
const fs = require('node:fs');
const path = require('node:path');
const { filmsBin, ep7Bin } = require('../../looklab/bank.js');
const CODE = require('../../looklab/photocode.js');
const { films } = JSON.parse(fs.readFileSync(path.join(__dirname, '../../looklab/films.json'), 'utf8'));
const [camera, folder] = process.argv.slice(2);
const look = (f) => ({ ...f, blacks: -3, clarity: 2, split: [5, 4, 0, 0] });
if (camera === 'om3') fs.writeFileSync(path.join(folder, 'FILMS.BIN'), filmsBin(films.slice(0, 20).map(look)));
else if (camera === 'ep7') fs.writeFileSync(path.join(folder, 'LOOKS.BIN'), ep7Bin(films.slice(0, 32).map(look)));
else if (camera === 'recipes') {
  const list = films.slice(0, 20).map(look), n = CODE.note(list[3]);
  n.film = Number(Object.entries(CODE.FILMS).find(([, name]) => name === 'Gold 200')[0]); list[3] = CODE.look(n);
  fs.writeFileSync(path.join(folder, 'RECIPES.TXT'), CODE.recipesTxt(list));
} else throw new Error('om3, ep7 or recipes');
