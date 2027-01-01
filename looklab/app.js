// LookLab for Caduceus for OM-5. No build step, no server: everything stays in this browser.
// The preview's colour numbers (sector centres and widths, the gains fitted to a camera, the WB gains) are those of
// Caduceus for OM-3's LookLab (androidfanman/caduceus-om3, webapp/src/preview.ts, Apache-2.0), which fitted them to
// the OM-3. The OM-5 Mark II has the same colour engine as far as this project knows, but nothing here has been
// compared with an OM-5 photo: the preview shows direction and rough strength only.
'use strict';

const SECTORS = ['Yellow', 'Orange', 'Orange-red', 'Red', 'Magenta', 'Violet', 'Blue', 'Blue-cyan', 'Cyan', 'Green-cyan', 'Green', 'Yellow-green'];
const SWATCH = ['#f2d600', '#f59a00', '#f05a00', '#e0102a', '#d4157a', '#7a33cc', '#2a4fd8', '#1f8fe0', '#12b8c8', '#10b87a', '#3aa935', '#a3c81e'];
const BANK = typeof module !== 'undefined' ? require('./bank.js') : LookBank;   // the other two cameras' files
const CODE = typeof module !== 'undefined' ? require('./photocode.js') : PhotoCode;   // the recipe in a photo
const NAME_MAX = 12;
// What a save makes: the camera, the file's name, how many recipes it holds, where it goes
const TARGETS = {
  recipes: { camera: 'OM-5', file: 'RECIPES.TXT', max: CODE.RECIPES_MAX, make: (films) => CODE.recipesTxt(films, own), put: 'It goes in the folder OMKIT/CADCOLOR on the SD card, over the one there.',
    hint: 'All of your OM-5\'s recipes are in one file on the SD card: OMKIT/CADCOLOR/RECIPES.TXT. Open that file here, change what you like, and save it back.' },
  om3: { camera: 'OM-3', file: 'FILMS.BIN', max: 20, make: BANK.filmsBin, put: 'Put it in the folder OM3MOD on the SD card.',
    hint: 'Put the file, FILMS.BIN, in the folder OM3MOD on the SD card (Caduceus for OM-3 v0.41 or later). An OM-5 lists its recipes under Add, so one card does for both.' },
  ep7: { camera: 'E-P7', file: 'LOOKS.BIN', max: 32, make: BANK.ep7Bin, put: 'Put it in the folder EP7MOD on the SD card.',
    hint: 'Put the file, LOOKS.BIN, in the folder EP7MOD on the SD card. An OM-5 lists its recipes under Add, so one card does for both.' },
};
const RANGE = { hue: 7, light: 7, sat: 5, wb: 7, contrast: 2, sharpness: 2, shading: 5, tone: 7 };
const SAMPLES = [['frames', 'Picture frames'], ['portrait', 'Portrait'], ['taxi', 'Yellow taxi'], ['meadow', 'Mountain meadow'], ['ocean', 'Harbour']];
const STORE = 'caduceus-om5-looklab/1';

// ---------------------------------------------------------------- recipes
const blank = (name = 'New recipe') => ({ name, hue: Array(12).fill(0), light: Array(12).fill(0), sat: Array(12).fill(0), wb: null,
  contrast: 0, sharpness: 0, shading: 0, shadows: 0, midtones: 0, highlights: 0 });
const clone = (f) => JSON.parse(JSON.stringify(f));

function nameProblem(name) {
  if (!name.length) return 'The name is empty.';
  if (name !== name.trim()) return 'No spaces at the start or end.';
  if (name.length > NAME_MAX) return `At most ${NAME_MAX} characters (${name.length}).`;
  if (!/^[\x20-\x7e]+$/.test(name)) return 'Plain letters, digits, spaces and punctuation only.';
  if (name.includes('@')) return 'Use a name without @; the camera treats it as a display command.';
  return null;
}

const KELVINS = BANK.KELVINS;

// ---------------------------------------------------------------- state
const $ = (id) => document.getElementById(id);
const el = (tag, attrs = {}, ...kids) => { const e = document.createElement(tag); for (const [k, v] of Object.entries(attrs)) { if (k === 'class') e.className = v; else if (k.startsWith('on')) e.addEventListener(k.slice(2), v); else if (v !== false && v != null) e.setAttribute(k, v); } for (const c of kids) e.append(c); return e; };
let library = [], films = [], sel = 0, tab = 'sat', srcData = null, showOriginal = false, sample = 'frames', target = 'recipes';
// The RECIPES.TXT that was opened: the camera's save number, its black and white recipes, and where it was opened from (Chrome
// and Edge let a page write a file back)
let own = { save: 0, mono: [] }, handle = null, was = '', warned = false;

const menu = (t) => (TARGETS[t] ? t : 'recipes');
function save() { try { localStorage.setItem(STORE, JSON.stringify({ films, sel, sample, target, own })); } catch (e) { /* private mode */ } }
function load() { try { const s = JSON.parse(localStorage.getItem(STORE)); if (s && Array.isArray(s.films) && s.films.length) { films = s.films; sel = Math.min(s.sel | 0, films.length - 1); sample = s.sample || sample; target = menu(s.target); if (s.own && Array.isArray(s.own.mono)) own = s.own; return true; } } catch (e) { /* none */ } return false; }
const cur = () => films[sel];
const sgn = (v) => (v > 0 ? '+' + v : v === 0 ? '±0' : String(v));
function say(text, bad) { const m = $('msg'); m.textContent = text; m.className = bad ? 'msg bad' : 'msg'; }

// ---------------------------------------------------------------- views
function drawList() {
  const ul = $('films'); ul.replaceChildren();
  films.forEach((f, k) => {
    ul.append(el('li', { class: k === sel ? 'on' : '', onclick: () => { sel = k; drawAll(); } },
      el('span', { class: 'num' }, String(k + 1)), el('span', { class: 'nm' }, (f.name || '(no name)') + (f.file && f.file.fav ? ' ★' : ''))));
  });
  const bw = $('mono'); bw.replaceChildren(); $('bw').hidden = !own.mono.length || target !== 'recipes';
  own.mono.forEach((m, k) => bw.append(el('li', {}, el('span', { class: 'nm' }, m.name + (m.fav ? ' ★' : '')), el('button', { type: 'button', 'aria-label': `Remove ${m.name}`, onclick: () => { own.mono.splice(k, 1); drawAll(); } }, '×'))));
  const { max, camera, hint } = TARGETS[target];
  $('count').textContent = `${films.length} of ${max}`;
  $('add').disabled = $('dup').disabled = films.length >= max;
  $('target').value = target; $('savebin').textContent = handle && target === 'recipes' ? 'Save to the file' : `Save for ${camera}`; $('where').textContent = hint;
  $('del').disabled = films.length <= 1; $('up').disabled = sel === 0; $('down').disabled = sel >= films.length - 1;
}

function slider(label, get, set, n, colour, lo = -n) {
  const val = el('output', {}, lo < 0 ? sgn(get()) : String(get()));
  const inp = el('input', { type: 'range', min: lo, max: n, step: 1, value: get(), 'aria-label': label,
    oninput: () => { set(Number(inp.value)); val.textContent = lo < 0 ? sgn(get()) : String(get()); changed(); }, ondblclick: () => { inp.value = 0; set(0); val.textContent = lo < 0 ? sgn(0) : '0'; changed(); } });
  return el('label', { class: 'row' }, el('span', { class: 'lbl' }, colour ? el('i', { class: 'sw', style: `background:${colour}` }) : '', label), inp, val);
}

function drawEditor() {
  const f = cur(), ed = $('editor'); ed.replaceChildren();
  const name = el('input', { type: 'text', value: f.name, maxlength: NAME_MAX, id: 'name', 'aria-label': 'Recipe name',
    oninput: () => { f.name = name.value; const p = nameProblem(f.name); say(p || '', !!p); drawList(); save(); } });
  ed.append(el('div', { class: 'namerow' }, el('label', { for: 'name' }, 'Name'), name, el('span', { class: 'hint' }, `${NAME_MAX} characters`)));
  if (f.only) ed.append(el('p', { class: 'hint' }, f.only === 'ep7' ? 'A black and white recipe: only an E-P7 file can hold it, and the preview shows it in colour.' : 'A recipe with a Channel Swap: only an OM-3 file can hold it, and the preview does not show the swap.'));
  const tabs = el('div', { class: 'tabs', role: 'tablist' });
  for (const [id, label] of [['sat', 'Saturation'], ['hue', 'Hue'], ['light', 'Lightness']]) tabs.append(el('button', { class: tab === id ? 'on' : '', role: 'tab', 'aria-selected': tab === id, onclick: () => { tab = id; drawEditor(); } }, label));
  ed.append(el('h3', {}, 'Colour wheel'), tabs);
  const help = { sat: 'How strong each colour is.', hue: 'Turns a colour toward its neighbour on the wheel.', light: 'Makes a colour brighter or darker.' }[tab];
  ed.append(el('p', { class: 'hint' }, help + ' Double-click a slider to zero it. The camera\'s own editor reaches ±5.'));
  const grid = el('div', { class: 'grid' });
  SECTORS.forEach((s, i) => grid.append(slider(s, () => f[tab][i], (v) => { f[tab][i] = v; }, RANGE[tab], SWATCH[i])));
  ed.append(grid);
  ed.append(el('h3', {}, 'Tone'), el('div', { class: 'grid' },
    slider('Shadows', () => f.shadows, (v) => { f.shadows = v; }, RANGE.tone), slider('Midtones', () => f.midtones, (v) => { f.midtones = v; }, RANGE.tone),
    slider('Highlights', () => f.highlights, (v) => { f.highlights = v; }, RANGE.tone), slider('Contrast', () => f.contrast, (v) => { f.contrast = v; }, RANGE.contrast),
    slider('Sharpness', () => f.sharpness, (v) => { f.sharpness = v; }, RANGE.sharpness, '', target === 'om3' || target === 'recipes' || f.sharpness < -2 ? -5 : -2), slider('Shading', () => f.shading, (v) => { f.shading = v; }, RANGE.shading)));
  const on = el('input', { type: 'checkbox', id: 'wbon', onchange: () => { f.wb = on.checked ? [0, 0] : null; changed(); drawEditor(); } }); on.checked = !!f.wb;
  ed.append(el('h3', {}, 'White balance shift'), el('label', { class: 'check', for: 'wbon' }, on, ' This recipe sets the A/B and G/M shift (otherwise the camera sets both to 0)'));
  if (f.wb) ed.append(el('div', { class: 'grid' }, slider('A/B (amber +)', () => f.wb[0], (v) => { f.wb[0] = v; }, RANGE.wb), slider('G/M (green +)', () => f.wb[1], (v) => { f.wb[1] = v; }, RANGE.wb)));
  {   // R5-3: the WB mode Studio applies with this recipe
    const names = { '': 'Daylight (default)', camera: "Camera's", auto: 'Auto', daylight: 'Daylight', shade: 'Shade', cloudy: 'Cloudy', kelvin: 'Kelvin' };
    const mode = el('select', { id: 'wbmode', onchange: () => {
      if (mode.value) f.wb_mode = mode.value; else delete f.wb_mode;
      if (f.wb_mode === 'kelvin') f.kelvin = f.kelvin || 3200; else delete f.kelvin;
      changed(); drawEditor(); } });
    for (const [v, t] of Object.entries(names)) { const o = el('option', { value: v }, t); if ((f.wb_mode || '') === v) o.selected = true; mode.append(o); }
    const row = el('label', { for: 'wbmode' }, 'Studio WB mode ', mode);
    if (f.wb_mode === 'kelvin') {
      const k = el('select', { id: 'wbkelvin', onchange: () => { f.kelvin = Number(k.value); changed(); } });
      for (const v of KELVINS) { const o = el('option', { value: v }, `${v} K`); if (v === f.kelvin) o.selected = true; k.append(o); }
      row.append(' ', k);
    }
    ed.append(row);
  }
  drawMore(f, ed);
  ed.append(el('p', { class: 'hint' }, 'Sharpness is not shown in the preview. The shift is applied to whatever white balance mode the camera is on.'));
}

// The settings beside the colour wheel and tone
function drawMore(f, ed) {
  const row = (label, key, n, lo) => slider(label, () => f[key] || 0, (v) => { f[key] = v; }, n, '', lo);
  ed.append(el('h3', {}, 'More settings'), el('p', { class: 'hint' }, target === 'recipes' ? 'The preview shows only Saturation of them.' : 'The preview does not show them.'));
  const grid = el('div', { class: 'grid' }, ...(target === 'recipes' ? [row('Saturation (5 % a step)', 'csat', 10, -20)] : []), row('Blacks', 'blacks', 7), row('Whites', 'whites', 7), row('Glow', 'glow', 5, 0), row('Halation', 'halation', 5, 0), row('Clarity', 'clarity', 5, target === 'recipes' || f.clarity < 0 ? -5 : 0), row('Grain', 'grain', 3, 0), ...(target === 'recipes' ? [row('Border (black to white)', 'border', 5)] : []));
  const iso = el('select', { id: 'iso', onchange: () => { f.iso = Number(iso.value); changed(); } });
  for (const n of [0, ...BANK.ISO_LIST]) { const o = el('option', { value: n }, n ? `ISO ${n}` : "None (the camera's stays)"); if ((f.iso || 0) === n) o.selected = true; iso.append(o); }
  ed.append(grid, el('label', { for: 'iso' }, 'ISO for photos ', iso), el('p', { class: 'hint' }, 'The camera changes to it with this recipe and back to yours after it. For the OM-3 and the OM-5; the OM-5 goes from L64 to 25600 and takes the nearest it has.'));
  const split = (at) => (v) => { f.split = [...(f.split || BANK.MORE.split)]; f.split[at] = v; };
  for (const [label, at] of [['Shadows', 0], ['Highlights', 2]]) {
    const c = el('select', { 'aria-label': `${label} tint colour`, onchange: () => { split(at)(Number(c.value)); changed(); } });
    SECTORS.forEach((s, i) => { const o = el('option', { value: i }, s); if ((f.split || BANK.MORE.split)[at] === i) o.selected = true; c.append(o); });
    ed.append(el('label', { class: 'check' }, `${label} tint `, c), slider(`${label} tint`, () => (f.split || BANK.MORE.split)[at + 1], split(at + 1), 10, '', 0));
  }
  ed.append(row('Tint balance', 'balance', 5));
  const kept = [(f.rgb || []).some(Boolean) && 'RGB curves', (f.mix || []).some(Boolean) && 'a colour mix'].filter(Boolean);
  if (kept.length) ed.append(el('p', { class: 'hint' }, `This recipe also has ${kept.join(' and ')}. LookLab keeps them as they are.`));
  const n = f.from && f.from.om5;
  if (!n) return;
  const only = [n.film && `the film preset ${CODE.FILMS[n.film] || 'of a file OMKit does not come with'} as its base`, n.curve.length && 'a tone curve', n.grade.some(Boolean) && 'a colour grade', n.tints[3] && 'a midtone tint',
    n.gnd[0] && 'a graduated ND', n.art.some(Boolean) && 'an art effect'].filter(Boolean);
  if (only.length) ed.append(el('p', { class: 'hint' }, `This recipe also has ${only.join(', ').replace(/, ([^,]*)$/, ' and $1')}. The preview does not show ${only.length > 1 ? 'them' : 'it'}, and only the OM-5 has ${only.length > 1 ? 'them' : 'it'}.`));
}

// What a photo from an earlier card did not say, for the message
function missingText(n) {
  if (n.later) return ' It was made with a newer Caduceus: settings this LookLab does not know are left out.';
  if (!n.whole) return ` This photo names only the colour settings: ${n.hasCells ? '' : 'saturation, contrast, tone, '}sharpness, white balance mode and effects are not in it.`;
  return n.hasCells ? '' : ' Its recipe was too long for the photo: saturation, contrast and tone are not in it.';
}
// Recipes from photos or pasted text, after the ones that are there
function addRecipes(notes, from) {
  const room = TARGETS[target].max - films.length;
  if (notes.length > room) { drawAll(); throw new Error(`The ${TARGETS[target].camera}'s file holds ${TARGETS[target].max} recipes: remove ${notes.length - room} first.`); }
  notes.forEach((n) => films.push(CODE.look(n)));
  sel = films.length - 1; drawAll();
  say(`${from}: ${notes.length > 1 ? `${notes.length} recipes` : cur().name} added.${notes.length === 1 ? missingText(notes[0]) : ''}`);
}

// What the recipes lose in the file being saved, for the message under the button
function lostText(kind = target) {
  const all = {};
  films.forEach((f) => (BANK.lost(f, kind) || []).forEach((w) => { (all[w] = all[w] || []).push(f.name); }));
  const parts = Object.entries(all).map(([what, names]) => `${what} (${names.length > 3 ? `${names.length} recipes` : names.join(', ')})`);
  if (kind !== 'recipes' && own.mono.length) parts.push(`the black and white recipes from RECIPES.TXT (${own.mono.length})`);
  return parts.length ? ` Not in this file: ${parts.join('; ')}.` : '';
}
async function saveFile() {
  const { file, max, make, put } = TARGETS[target], out = films.filter((f) => !BANK.lost(f, target)).map((f) => f.name);
  if (out.length) throw new Error(`${out.join(', ')}: ${target === 'ep7' ? 'a Channel Swap recipe is for the OM-3 only' : target === 'om3' ? 'a black and white recipe is for the E-P7 only' : 'black and white and Channel Swap recipes of another camera are for that camera only'}. Remove ${out.length > 1 ? 'them' : 'it'} first.`);
  if (films.length > max) throw new Error(`${file} holds ${max} recipes: remove ${films.length - max} first.`);
  for (const f of films) { const p = nameProblem(f.name); if (p) throw new Error(`${f.name || 'A recipe'}: ${p}`); }
  const b = make(films), n = films.length + (target === 'recipes' ? own.mono.length : 0), text = new TextDecoder().decode(b);
  if (handle && target === 'recipes') {
    let now = null;
    try { now = await (await handle.getFile()).text(); } catch (e) { /* the card is out: said below */ }
    if (now !== null && now !== was && !warned) { warned = true; throw new Error(`${handle.name} has changed since you opened it here, perhaps in the camera. Open it again to see it as it is now, or press Save again to write over it.`); }
    try {
      const w = await handle.createWritable(); await w.write(b); await w.close();
      if (await (await handle.getFile()).text() !== text) throw new Error('not written');
      was = text; warned = false; say(`${handle.name} saved: ${n} recipes. Eject the card before you take it out.`); return;
    } catch (e) { handle = null; drawList(); throw new Error(`The file could not be written. Is the card still in, and may this page write to it? Press Save to download ${file} instead.`); }
  }
  download(b, file);
  say(`${file} saved: ${n} recipes. ${put} If your browser added a number to the name, rename it to ${file}.${lostText()}`);
}
// Any file of the three cameras: { films, camera, own, note }
function openFile(buf) {
  const text = new TextDecoder().decode(buf);
  if (/^\ufeff?(#|\d*\*? *Caduceus)/.test(text)) {
    const r = CODE.readRecipes(text), damage = [r.bad && `${r.bad} damaged ${r.bad > 1 ? 'lines are' : 'line is'} left out`, r.cut && 'some recipes at its end are missing'].filter(Boolean);
    if (!r.looks.length && !r.mono.length) throw new Error('There are no recipes in this file.');
    return { films: r.looks, camera: 'recipes', own: { save: r.save, mono: r.mono }, note: damage.length ? ` The file is damaged: ${damage.join(', and ')}. The camera's safety copy, RECIPES.BAK beside it, may have them: open that one.` : '' };
  }
  const other = BANK.readBank(buf);
  if (!other) throw new Error('This is not a recipe file of an OM-5, OM-3 or E-P7 with Caduceus.');
  if (!other.films.length) throw new Error('There are no recipes in this file.');
  return other;
}
function takeFile(buf, name, from) {
  const got = openFile(buf); films = got.films.length ? got.films : [blank()]; own = got.own || { save: 0, mono: [] }; target = menu(got.camera); sel = 0;
  handle = target === 'recipes' ? from || null : null; was = handle ? new TextDecoder().decode(buf) : ''; warned = false; drawAll();
  say(`${name}: ${got.films.length + own.mono.length} recipes opened${{ recipes: '', om3: ' from an OM-3 file', ep7: ' from an E-P7 file' }[got.camera]}.${got.note || ''}`, !!got.note);
}

// The LUTs made into films on this visit, by the number a recipe names them with: the preview puts the recipe over them
const filmLooks = {};
function throughFilm(src, lut) {
  const d = new Uint8ClampedArray(src.data), o = [0, 0, 0];
  for (let i = 0; i < d.length; i += 4) { LUT.sample(lut, [d[i] / 255, d[i + 1] / 255, d[i + 2] / 255], o); d[i] = 255 * o[0]; d[i + 1] = 255 * o[1]; d[i + 2] = 255 * o[2]; }
  return { data: d, width: src.width, height: src.height };
}
let tabNow = 'recipes';
function show(name) {
  tabNow = name; document.querySelectorAll('[data-view]').forEach((e) => { e.hidden = e.dataset.view !== name; });
  document.querySelectorAll('#views button').forEach((b) => { b.className = b.value === name ? 'on' : ''; b.setAttribute('aria-pressed', b.value === name); });
  if (name === 'luts') LutView.samples(); LutView.result(); drawPreview();
}

let pending = 0;
function drawPreview() {
  if (!srcData) return;
  cancelAnimationFrame(pending);
  pending = requestAnimationFrame(() => {
    const c = $('view'), ctx = c.getContext('2d');
    if (showOriginal) { ctx.putImageData(srcData, 0, 0); return; }
    if (tabNow === 'luts') { LutView.paint(srcData, ctx); return; }
    const out = ctx.createImageData(srcData.width, srcData.height), film = cur().from && cur().from.om5 && filmLooks[cur().from.om5.film];
    render(film ? throughFilm(srcData, film) : srcData, out, cur()); ctx.putImageData(out, 0, 0);
  });
}
function changed() { save(); drawPreview(); }
function drawAll() { drawList(); drawEditor(); drawPreview(); save(); }

function setImage(img) {
  const c = $('view'), k = Math.min(1, 900 / Math.max(img.naturalWidth || img.width, img.naturalHeight || img.height));
  c.width = Math.round((img.naturalWidth || img.width) * k); c.height = Math.round((img.naturalHeight || img.height) * k);
  const ctx = c.getContext('2d', { willReadFrequently: true }); ctx.drawImage(img, 0, 0, c.width, c.height);
  srcData = ctx.getImageData(0, 0, c.width, c.height); drawPreview();
}
const samplePath = (id) => `samples/${id}.jpg`;
function loadSample(id) { sample = id; const img = new Image(); img.onload = () => setImage(img); img.src = samplePath(id); save(); }

function download(bytes, name) { const a = el('a', { href: URL.createObjectURL(new Blob([bytes], { type: 'application/octet-stream' })), download: name }); document.body.append(a); a.click(); setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 500); }

function fillLibrary() {
  const s = $('lib'); s.replaceChildren(el('option', { value: '' }, 'Add a recipe from the library…'));
  const groups = { neg: 'Colour negative', slide: 'Slide film', fuji: 'Fujifilm simulations', instant: 'Instant film', print: 'Cinema print' };
  for (const [g, label] of Object.entries(groups)) { const og = el('optgroup', { label }); library.filter((f) => f.group === g).forEach((f) => og.append(el('option', { value: f.name, title: f.desc }, libName(f)))); if (og.children.length) s.append(og); }
}
// Five have a name of their own: OMKit's film presets, which Studio lists beside the recipes, are called that already (D291)
const OWN_NAMES = { 'Portra 400': 'Soft Warm', 'Portra 160': 'Soft Natural', 'Gold 200': 'Golden Hour', 'Ektar 100': 'Bold Colour', 'Pro 400H': 'Cool Pastel' };
const libName = (f) => OWN_NAMES[f.name] || f.name;
const fromLib = (f) => ({ name: libName(f), hue: [...f.hue], light: [...f.light], sat: [...f.sat], wb: f.wb ? [...f.wb] : null, contrast: f.contrast, sharpness: f.sharpness, shading: f.shading, shadows: f.shadows, midtones: f.midtones, highlights: f.highlights, ...(f.wb_mode ? { wb_mode: f.wb_mode } : {}), ...(f.kelvin ? { kelvin: f.kelvin } : {}) });
// The ten that a card without a recipe file starts with too (starters.h)
const STARTERS = ['Portra 400', 'Portra 160', 'Gold 200', 'Ektar 100', 'Kodachrome64', 'CineStill800', 'Velvia 50', 'Provia 100F', 'Pro 400H', 'Superia 400'];
const starters = (all = library) => STARTERS.map((n) => all.find((f) => f.name === n)).filter(Boolean).map(fromLib);

async function start() {
  try { library = (await (await fetch('films.json')).json()).films; } catch (e) { library = []; }
  if (!load()) { films = starters(); if (!films.length) films = [blank()]; }
  fillLibrary();
  const ss = $('sample'); SAMPLES.forEach(([id, label]) => ss.append(el('option', { value: id }, label))); ss.value = sample;
  ss.onchange = () => loadSample(ss.value);
  $('photo').onchange = (e) => { const file = e.target.files[0]; if (!file) return; const img = new Image(); img.onload = () => { setImage(img); URL.revokeObjectURL(img.src); }; img.src = URL.createObjectURL(file); };
  $('lib').onchange = (e) => { const f = library.find((x) => x.name === e.target.value); e.target.value = ''; if (!f || films.length >= TARGETS[target].max) return; films.push(fromLib(f)); sel = films.length - 1; drawAll(); say(f.desc); };
  $('target').onchange = (e) => { target = e.target.value; drawAll(); say(lostText().trim()); };
  $('add').onclick = () => { films.push(blank()); sel = films.length - 1; drawAll(); };
  $('dup').onclick = () => { const c = clone(cur()); delete c.file; films.splice(sel + 1, 0, c); sel++; drawAll(); };
  $('del').onclick = () => { films.splice(sel, 1); sel = Math.min(sel, films.length - 1); drawAll(); };
  $('up').onclick = () => { [films[sel - 1], films[sel]] = [films[sel], films[sel - 1]]; sel--; drawAll(); };
  $('down').onclick = () => { [films[sel + 1], films[sel]] = [films[sel], films[sel + 1]]; sel++; drawAll(); };
  $('reset').onclick = () => { const n = cur().name, own = cur().from && cur().from.om5; if (own) { films[sel] = { ...CODE.look(own), name: n, ...(cur().file ? { file: cur().file } : {}) }; drawAll(); say(`${n}: back to the recipe as it came.`); return; } const lib = library.find((x) => libName(x) === n || x.name === n); films[sel] = lib ? { ...fromLib(lib), name: n } : blank(n); drawAll(); say(lib ? `${n}: back to the library's values.` : `${n}: all values zero.`); };
  $('savebin').onclick = async () => { try { await saveFile(); } catch (e) { say(e.message, true); } };
  $('fromphoto').onchange = async (e) => { const list = [...e.target.files]; e.target.value = ''; if (!list.length) return; try {
    const notes = [], without = [];
    for (const file of list) {
      const buf = await file.arrayBuffer(), n = CODE.isPhoto(buf) ? CODE.fromPhoto(buf) : null;
      if (n) { if (!notes.some((x) => JSON.stringify(x) === JSON.stringify(n))) notes.push(n); } else without.push(CODE.isPhoto(buf) && CODE.isOM3Photo(buf) ? `${file.name} is from an OM-3: open it in the LookLab of Caduceus for OM-3.` : `${file.name} has no recipe.`);
    }
    if (!notes.length) throw new Error(`${without.slice(0, 3).join(' ')} It has to be the camera's own JPEG or ORF, taken with a colour recipe of Studio's. Apps and sites often take this text out of a photo.`);
    addRecipes(notes, list.length > 1 ? `${list.length} photos` : list[0].name); if (without.length) say(`${$('msg').textContent} ${without.slice(0, 3).join(' ')}`);
  } catch (err) { say(err.message, true); } };
  $('paste').onclick = () => { const b = $('pastebox'); b.hidden = !b.hidden; if (!b.hidden) $('code').focus(); };
  $('pasteadd').onclick = () => { try {
    const notes = CODE.fromText($('code').value); if (!notes.length) throw new Error('No recipe in this text. A code starts with "Caduceus" and has to be complete, in one line.');
    addRecipes(notes, 'Pasted'); $('code').value = ''; $('pastebox').hidden = true;
  } catch (err) { say(err.message, true); } };
  $('copy').onclick = async () => { try {
    const p = nameProblem(cur().name); if (p) throw new Error(p);
    if (cur().only) throw new Error('A black and white or Channel Swap recipe has no code.');
    const text = CODE.line(cur());
    try { await navigator.clipboard.writeText(text); say(`The code of ${cur().name} is copied. Anyone can paste it into LookLab.`); }
    catch (err) { $('pastebox').hidden = false; $('code').value = text; $('code').select(); say('Copy the code from the box.'); }
  } catch (err) { say(err.message, true); } };
  $('openbin').onchange = async (e) => { const file = e.target.files[0]; e.target.value = ''; if (!file) return; try { takeFile(await file.arrayBuffer(), file.name); } catch (err) { say(err.message, true); } };
  $('openbin').onclick = async (e) => {                       // where the page can write the file back
    if (!window.showOpenFilePicker) return;
    e.preventDefault();
    try { const [h] = await window.showOpenFilePicker(), file = await h.getFile(); takeFile(await file.arrayBuffer(), file.name, h); } catch (err) { if (err.name !== 'AbortError') say(err.message, true); }
  };
  $('starter').onclick = () => { films = starters(); own = { save: 0, mono: [] }; handle = null; sel = 0; drawAll(); say('The ten starter recipes.'); };
  const v = $('view'), hold = (on) => () => { if (on && tabNow === 'luts') return; showOriginal = on; drawPreview(); };
  v.addEventListener('pointerdown', hold(true)); v.addEventListener('pointerup', hold(false)); v.addEventListener('pointerleave', hold(false));
  document.querySelectorAll('#views button').forEach((b) => { b.onclick = () => show(b.value); });
  LutView.begin(); drawList(); drawEditor(); loadSample(sample);
}
if (typeof document !== 'undefined') start();
if (typeof module !== 'undefined') module.exports = { nameProblem, openFile, fromLib, libName, starters };
