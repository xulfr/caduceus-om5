// LookLab for Caduceus for OM-5. No build step, no server: everything stays in this browser.
// Everything in the list is a recipe: one of sliders, one on a film of OMKit's, one on a LUT (films.js). They are opened, edited,
// shown, mixed and saved the same way.
'use strict';

const SECTORS = ['Yellow', 'Orange', 'Orange-red', 'Red', 'Magenta', 'Violet', 'Blue', 'Blue-cyan', 'Cyan', 'Green-cyan', 'Green', 'Yellow-green'];
const SWATCH = ['#f2d600', '#f59a00', '#f05a00', '#e0102a', '#d4157a', '#7a33cc', '#2a4fd8', '#1f8fe0', '#12b8c8', '#10b87a', '#3aa935', '#a3c81e'];
const BANK = typeof module !== 'undefined' ? require('./bank.js') : LookBank;   // the other two cameras' files
const CODE = typeof module !== 'undefined' ? require('./photocode.js') : PhotoCode;   // the recipe in a photo
if (typeof module !== 'undefined') globalThis.Films = require('./films.js');
const NAME_MAX = 12;
// What a save makes: the camera, the file's name, how many recipes it holds, where it goes
const TARGETS = {
  recipes: { camera: 'OM-5', file: 'IMPORT.TXT', max: CODE.RECIPES_MAX, make: (films) => CODE.recipesTxt(films, own, Films.lines(films, own.came)), put: 'It goes in the folder OMKIT/RECIPES on the SD card, over the one there.',
    hint: 'The recipes you load are in OMKIT/RECIPES/IMPORT.TXT on the SD card. Open that file here, change what you like, and save it back. CAMERA.TXT beside it has those you made or changed in the camera: open it to take them over.' },
  om3: { camera: 'OM-3', file: 'FILMS.BIN', max: 20, make: (films) => BANK.filmsBin(films.map(Films.flat)), put: 'Put it in the folder OM3MOD on the SD card.',
    hint: 'Put the file, FILMS.BIN, in the folder OM3MOD on the SD card (Caduceus for OM-3 v0.41 or later). An OM-5 lists its recipes under Add, so one card does for both.' },
  ep7: { camera: 'E-P7', file: 'LOOKS.BIN', max: 32, make: (films) => BANK.ep7Bin(films.map(Films.flat)), put: 'Put it in the folder EP7MOD on the SD card.',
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
// The recipe file that was opened: the camera's save number, its black and white recipes, the films in it by number, and where it was opened from (Chrome
// and Edge let a page write a file back)
let own = { save: 0, mono: [], came: [] }, handle = null, was = '', warned = false;

const menu = (t) => (TARGETS[t] ? t : 'recipes');
function save() { try { localStorage.setItem(STORE, JSON.stringify({ films, sel, sample, target, own, carried: Films.carried().map((f) => f.line) })); } catch (e) { /* private mode */ } }
function load() { try { const s = JSON.parse(localStorage.getItem(STORE)); if (s && Array.isArray(s.films) && s.films.length) { (s.carried || []).forEach(Films.addLine); films = s.films; sel = Math.min(s.sel | 0, films.length - 1); sample = s.sample || sample; target = menu(s.target); if (s.own && Array.isArray(s.own.mono)) own = s.own; return true; } } catch (e) { /* none */ } return false; }
const cur = () => films[sel];
const sgn = (v) => (v > 0 ? '+' + v : v === 0 ? '±0' : String(v));
function say(text, bad) { const m = $('msg'); m.textContent = text; m.className = bad ? 'msg bad' : 'msg'; }

// ---------------------------------------------------------------- views
function drawList() {
  const ul = $('films'); ul.replaceChildren();
  films.forEach((f, k) => {
    ul.append(el('li', { class: k === sel ? 'on' : '', onclick: () => { sel = k; drawAll(); } },
      el('span', { class: 'num' }, String(k + 1)), el('span', { class: 'nm' }, (f.name || '(no name)') + (f.file && f.file.fav ? ' ★' : '')), ...(Films.filmOf(f) && Films.filmOf(f).name !== f.name ? [el('span', { class: 'hint' }, `on ${Films.filmOf(f).name}`)] : [])));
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

const PARTS = [['SHIFTS', 'Each colour'], ['SAT', 'Saturation'], ['COLOUR', 'Colour mix'], ['TONE', 'Tone curve']];
// The film under the recipe, and which of its parts are sliders by now
function drawParts() {
  const f = cur(), box = $('parts'); if (!box) return; box.replaceChildren();
  const id = Films.idOf(f), film = Films.filmOf(f); if (!id) return;
  if (!film) { box.append(el('p', { class: 'hint' }, 'Made on a film that is not here, such as a LUT or a film file of your own. The preview shows it without that film. Open the film file, or the recipe file it is in, to have it here.')); return; }
  const open = CODE.note(f).parts[0], can = film.sliders ? film.sliders.parts : 0, list = el('ul', { class: 'parts' });
  for (const [key, label] of PARTS) {
    const p = Tables.P[key];
    if (film.mono && p === Tables.P.SAT) continue;
    list.append(el('li', {}, label, el('span', {}, open & p ? 'your sliders' : can & p ? 'exactly the film' : 'exactly the film, with no sliders of its own'),
      ...(open & p ? [el('button', { type: 'button', onclick: () => { Films.close(f, p); drawAll(); } }, 'Back to the film')] : [])));
  }
  box.append(el('p', { class: 'hint' }, el('strong', {}, `Made on ${film.name}. `), can ? 'The sliders below show what it does. Move one, and that part of the film becomes sliders, set as you see them: close to the film, not exactly it.' : 'Its colours cannot be put into sliders. What you set goes over them.'), list);
}

// The tone curve: drag a point, press on the line for a new one, double-click a point to take it away
function curveBox(get, set) {
  const NS = 'http://www.w3.org/2000/svg', svg = (tag, a) => { const e = document.createElementNS(NS, tag); for (const [k, v] of Object.entries(a)) e.setAttribute(k, v); return e; }, box = svg('svg', { id: 'curve', viewBox: '-6 -6 268 268', role: 'group', 'aria-label': 'Tone curve' });
  let pts = get(), held = -1;
  const draw = () => {
    const c = pts.map((p) => [...p]), d = Array.from({ length: 65 }, (_, k) => { const x = Math.min(255, 4 * k); return `${x} ${255 - Tables.curveAt(c, Tables.lin(x)) / 1023 * 255}`; });
    box.replaceChildren(...[64, 128, 192].flatMap((v) => [svg('line', { x1: v, x2: v, y1: 0, y2: 255 }), svg('line', { y1: v, y2: v, x1: 0, x2: 255 })]), svg('path', { d: `M${d.join('L')}` }));
    pts.forEach((p, k) => { const c = svg('circle', { cx: p[0], cy: 255 - p[1], r: 6, tabindex: 0, role: 'slider', 'aria-label': `Point ${k + 1}, in ${p[0]}`, 'aria-valuemin': 0, 'aria-valuemax': 255, 'aria-valuenow': p[1] }); c.onkeydown = (e) => { const by = { ArrowUp: 1, ArrowDown: -1 }[e.key]; if (!by) return; e.preventDefault(); move(k, p[0], p[1] + by); box.querySelectorAll('circle')[k].focus(); }; box.append(c); });
  };
  const limit = (v, lo, hi) => Math.max(lo, Math.min(hi, Math.round(v)));
  function move(k, x, y) { pts[k] = [limit(x, k ? pts[k - 1][0] + 1 : 0, k < pts.length - 1 ? pts[k + 1][0] - 1 : 255), limit(y, 0, 255)]; draw(); set(pts.map((p) => [...p])); }
  const at = (e) => { const r = box.getBoundingClientRect(); return [(e.clientX - r.left) / r.width * 268 - 6, 261 - (e.clientY - r.top) / r.height * 268]; }, near = ([x, y]) => pts.findIndex((p) => Math.hypot(p[0] - x, p[1] - y) < 14);
  box.onpointerdown = (e) => {
    const p = at(e); held = near(p); if (held < 0) { const k = pts.findIndex((q) => q[0] > p[0]); if (k < 1 || pts.length > 7 || pts[k][0] - pts[k - 1][0] < 3) return; pts.splice(k, 0, [0, 0]); held = k; move(k, p[0], p[1]); }
    box.setPointerCapture(e.pointerId); e.preventDefault();
  };
  box.onpointermove = (e) => { if (held >= 0) move(held, ...at(e)); }; box.onpointerup = box.onpointercancel = () => { held = -1; };
  box.ondblclick = (e) => { const k = near(at(e)); if (k < 1 || k > pts.length - 2) return; pts.splice(k, 1); draw(); set(pts.map((p) => [...p])); };
  draw(); return box;
}

function drawEditor() {
  const f = cur(), ed = $('editor'), P = Tables.P; ed.replaceChildren();
  // What the sliders show: the recipe with its film's values in it. `part`: the film's part that a slider is of
  let now = Films.shown(f);
  const ours = (label, part, get, set, ...rest) => slider(label, () => get(now), (v) => { const before = CODE.note(f).parts[0]; Films.edit(f, part, (n) => set(n, v)); now = Films.shown(f); if (CODE.note(f).parts[0] !== before) drawParts(); }, ...rest);
  const name = el('input', { type: 'text', value: f.name, maxlength: NAME_MAX, id: 'name', 'aria-label': 'Recipe name',
    oninput: () => { f.name = name.value; const p = nameProblem(f.name); say(p || '', !!p); drawList(); save(); } });
  ed.append(el('div', { class: 'namerow' }, el('label', { for: 'name' }, 'Name'), name, el('span', { class: 'hint' }, `${NAME_MAX} characters`)), el('div', { id: 'parts' })); drawParts();
  if (f.only) ed.append(el('p', { class: 'hint' }, f.only === 'ep7' ? 'A black and white recipe: only an E-P7 file can hold it, and the preview shows it in colour.' : 'A recipe with a Channel Swap: only an OM-3 file can hold it, and the preview does not show the swap.'));
  const tabs = el('div', { class: 'tabs', role: 'tablist' });
  for (const [id, label] of [['sat', 'Saturation'], ['hue', 'Hue'], ['light', 'Lightness']]) tabs.append(el('button', { class: tab === id ? 'on' : '', role: 'tab', 'aria-selected': tab === id, onclick: () => { tab = id; drawEditor(); } }, label));
  ed.append(el('h3', {}, 'Colour wheel'), tabs);
  const help = { sat: 'How strong each colour is.', hue: 'Turns a colour toward its neighbour on the wheel.', light: 'Makes a colour brighter or darker.' }[tab], key = tab === 'sat' ? 'cells' : tab;
  ed.append(el('p', { class: 'hint' }, help + ' Double-click a slider to zero it. The camera\'s own editor reaches ±5.'));
  const grid = el('div', { class: 'grid' });
  SECTORS.forEach((s, i) => grid.append(ours(s, P.SHIFTS, (n) => n[key][i], (n, v) => { n[key][i] = v; }, RANGE[tab], SWATCH[i])));
  ed.append(grid);
  ed.append(el('h3', {}, 'Tone'), el('div', { class: 'grid' },
    slider('Shadows', () => f.shadows, (v) => { f.shadows = v; }, RANGE.tone), slider('Midtones', () => f.midtones, (v) => { f.midtones = v; }, RANGE.tone),
    slider('Highlights', () => f.highlights, (v) => { f.highlights = v; }, RANGE.tone), slider('Contrast', () => f.contrast, (v) => { f.contrast = v; }, RANGE.contrast),
    ours('Blacks', P.TONE, (n) => n.bw[0], (n, v) => { n.bw[0] = v; }, 7), ours('Whites', P.TONE, (n) => n.bw[1], (n, v) => { n.bw[1] = v; }, 7)));
  if (target === 'recipes') {
    const straight = () => [[0, 0], [255, 255]], put = (c) => { const before = CODE.note(f).parts[0]; Films.edit(f, P.TONE, (n) => { n.curve = c; }); now = Films.shown(f); if (CODE.note(f).parts[0] !== before) drawEditor(); changed(); };
    ed.append(el('h3', {}, 'Tone curve'), curveBox(() => (now.curve.length ? CODE.copy(now.curve) : straight()), put), el('p', { class: 'hint' }, 'Drag a point. Press beside the line for a new one, up to eight; double-click one to take it away.'),
      el('div', { class: 'tools' }, el('button', { type: 'button', onclick: () => { put([]); drawEditor(); } }, 'Straight')));
    const rgb = el('details', { ontoggle: () => { rgbOpen = rgb.open; } }, el('summary', {}, 'Red, green and blue curves')); rgb.open = rgbOpen;
    [['Red', '#e0102a'], ['Green', '#3aa935'], ['Blue', '#2a4fd8']].forEach(([c, colour], k) => ['black', 'shadows', 'midtones', 'highlights', 'white'].forEach((z, i) => rgb.append(ours(`${c}, ${z}`, P.TONE, (n) => n.rgb[5 * k + i], (n, v) => { n.rgb[5 * k + i] = v; }, 10, colour))));
    ed.append(rgb, el('h3', {}, 'Colour'), el('div', { class: 'grid' }, ours('Saturation', P.SAT, (n) => n.csat[0], (n, v) => { n.csat[0] = v; }, 10, '', -20),
      ...['Red', 'Green', 'Blue'].flatMap((c, k) => [ours(`${c} hue`, P.COLOUR, (n) => n.mix[2 * k], (n, v) => { n.mix[2 * k] = v; }, 7), ours(`${c} strength`, P.COLOUR, (n) => n.mix[2 * k + 1], (n, v) => { n.mix[2 * k + 1] = v; }, 7)])), el('p', { class: 'hint' }, 'Hue and strength are Studio\'s Colour Mix: they turn and strengthen the camera\'s primary colours. Saturation goes in steps of 5 %.'));
  }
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
  drawMore(f, ed, ours);
}
let rgbOpen = false;

// The effects, the ISO and the tints
function drawMore(f, ed, ours) {
  const row = (label, key, n, lo) => slider(label, () => f[key] || 0, (v) => { f[key] = v; }, n, '', lo);
  ed.append(el('h3', {}, 'More settings'), el('p', { class: 'hint' }, 'The preview shows Shading and the tints of them. A white balance shift goes on whatever mode the camera is in.'));
  const grid = el('div', { class: 'grid' }, slider('Sharpness', () => f.sharpness, (v) => { f.sharpness = v; }, RANGE.sharpness, '', target === 'om3' || target === 'recipes' || f.sharpness < -2 ? -5 : -2), slider('Shading', () => f.shading, (v) => { f.shading = v; }, RANGE.shading),
    row('Glow', 'glow', 5, 0), row('Halation', 'halation', 5, 0), row('Clarity', 'clarity', 5, target === 'recipes' || f.clarity < 0 ? -5 : 0), row('Grain', 'grain', 3, 0), ...(target === 'recipes' ? [row('Border (black to white)', 'border', 5)] : []));
  const iso = el('select', { id: 'iso', onchange: () => { f.iso = Number(iso.value); changed(); } });
  for (const n of [0, ...BANK.ISO_LIST]) { const o = el('option', { value: n }, n ? `ISO ${n}` : "None (the camera's stays)"); if ((f.iso || 0) === n) o.selected = true; iso.append(o); }
  ed.append(grid, el('label', { for: 'iso' }, 'ISO for photos ', iso), el('p', { class: 'hint' }, 'The camera changes to it with this recipe and back to yours after it. For the OM-3 and the OM-5; the OM-5 goes from L64 to 25600 and takes the nearest it has.'));
  for (const [label, at] of [['Shadows', 0], ...(target === 'recipes' ? [['Midtones', 2]] : []), ['Highlights', 4]]) {
    const c = el('select', { 'aria-label': `${label} tint colour`, onchange: () => { Films.edit(f, 0, (n) => { n.tints[at] = Number(c.value); }); changed(); } });
    SECTORS.forEach((s, i) => { const o = el('option', { value: i }, s); if (CODE.note(f).tints[at] === i) o.selected = true; c.append(o); });
    ed.append(el('label', { class: 'check' }, `${label} tint `, c), ours(`${label} tint`, 0, (n) => n.tints[at + 1], (n, v) => { n.tints[at] = Number(c.value); n.tints[at + 1] = v; }, 10, '', 0));
  }
  ed.append(row('Tint balance', 'balance', 5));
  const kept = target === 'recipes' ? [] : [(f.rgb || []).some(Boolean) && 'RGB curves', (f.mix || []).some(Boolean) && 'a colour mix'].filter(Boolean);
  if (kept.length) ed.append(el('p', { class: 'hint' }, `This recipe also has ${kept.join(' and ')}. LookLab keeps them as they are.`));
  const n = f.from && f.from.om5;
  if (!n) return;
  const only = [n.grade.some(Boolean) && 'a colour grade', n.gnd[0] && 'a graduated ND', n.art.some(Boolean) && 'an art effect'].filter(Boolean);
  if (only.length) ed.append(el('p', { class: 'hint' }, `This recipe also has ${only.join(', ').replace(/, ([^,]*)$/, ' and $1')}, set in Studio. LookLab keeps ${only.length > 1 ? 'them' : 'it'} as ${only.length > 1 ? 'they are' : 'it is'}.`));
}

// What a photo from an earlier card did not say, for the message
function missingText(n) {
  if (n.film && !Films.get(n.film)) return ' It is made on a film that is not here, such as a LUT: a photo only names it. Copy the recipe\'s code, or open the recipe file it is in.';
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
  films.map((f) => (kind === 'recipes' ? f : Films.flat(f))).forEach((f) => (BANK.lost(f, kind) || []).forEach((w) => { (all[w] = all[w] || []).push(f.name); }));
  const parts = Object.entries(all).map(([what, names]) => `${what} (${names.length > 3 ? `${names.length} recipes` : names.join(', ')})`);
  if (kind !== 'recipes' && own.mono.length) parts.push(`the black and white recipes of your OM-5 (${own.mono.length})`);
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
    const came = r.films.map(Films.addLine), hurt = came.filter((id) => !id).length; if (hurt) damage.push(`${hurt} damaged ${hurt > 1 ? 'films are' : 'film is'} left out`);
    return { films: r.looks, camera: 'recipes', own: { save: r.save, mono: r.mono, kept: r.kept, came: came.filter(Boolean) }, note: damage.length ? ` The file is damaged: ${damage.join(', and ')}. If it is the camera's file, its safety copy beside it, ending in .BAK, may have them: open that one.` : '' };
  }
  const other = BANK.readBank(buf);
  if (!other) throw new Error('This is not a recipe file of an OM-5, OM-3 or E-P7 with Caduceus.');
  if (!other.films.length) throw new Error('There are no recipes in this file.');
  return other;
}
function takeFile(buf, name, from) {
  const got = openFile(buf); films = got.films.length ? got.films : [blank()]; own = got.own || { save: 0, mono: [], came: [] }; target = menu(got.camera); sel = 0;
  const loaded = /^IMPORT\b.*\.TXT$/i.test(name);             // only this one is written back: the camera's own is the camera's
  handle = target === 'recipes' && loaded ? from || null : null; was = handle ? new TextDecoder().decode(buf) : ''; warned = false; drawAll();
  say(`${name}: ${got.films.length + own.mono.length} recipes opened${{ recipes: '', om3: ' from an OM-3 file', ep7: ' from an E-P7 file' }[got.camera]}.${got.note || ''}${target === 'recipes' && !loaded && own.save ? ' These are the camera\'s own. Save makes an IMPORT.TXT of these alone. Then delete CAMERA.TXT, or its recipes stand over yours of the same name.' : ''}`, !!got.note);
}

// A recipe made on a film joins the list, whether the film is OMKit's, a LUT's or a file's
function addOn(id, note) {
  if (films.length >= TARGETS[target].max) throw new Error('Your list of recipes is full: remove one first.');
  films.push(note ? CODE.look(note) : Films.recipe(id)); sel = films.length - 1; show('recipes'); drawAll();
}
async function openAny(file, from) {
  if (/\.cube$/i.test(file.name)) { show('luts'); LutView.take([file]); return; }
  const buf = await file.arrayBuffer(); if (!/\.isp$/i.test(file.name)) { takeFile(buf, file.name, from); return; }
  const stem = file.name.replace(/\.isp$/i, ''), id = Films.fromBlock(stem.replace(/[^\x20-\x7e]|@/g, ' ').slice(0, NAME_MAX).trim() || 'Film', ISP.readFile(buf).block), old = Films.number(stem.toUpperCase().replace(/[^\x21-\x7e]|@/g, '_').slice(0, NAME_MAX)), on = films.filter((f) => Films.idOf(f) === old);
  if (!on.length) { addOn(id); say(`${file.name}: added as a recipe. Its film is saved with it.`); return; }
  on.forEach((f) => { f.from.om5.film = id; if (f.start) f.start.film = id; }); drawAll(); say(`${file.name}: now part of ${on.map((f) => f.name).join(', ')}. The file itself is no longer needed on the card.`);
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
    const out = ctx.createImageData(srcData.width, srcData.height), f = cur(), film = Films.filmOf(f);
    Preview.paint(srcData, out, Preview.change(CODE.note(f), film && film.block), f); ctx.putImageData(out, 0, 0);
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
  const s = $('lib'); s.replaceChildren(el('option', { value: '' }, 'Add a recipe…'));
  const groups = { own: 'Your LUTs and films', neg: 'Colour negative', slide: 'Slide film', print: 'Cinema', bw: 'Black and white', fuji: 'Fujifilm simulations', instant: 'Instant film', other: 'Other' };
  const all = [...Films.carried().map((f) => ({ group: 'own', value: `film ${f.id}`, name: f.name })), ...Films.presets().map((f) => ({ group: f.group, value: `film ${f.id}`, name: f.name })), ...library.map((f) => ({ group: f.group, value: f.name, title: f.desc, name: libName(f) }))];
  for (const [g, label] of Object.entries(groups)) { const og = el('optgroup', { label }); all.filter((f) => f.group === g).sort((a, b) => a.name.localeCompare(b.name, 'en', { numeric: true })).forEach((f) => og.append(el('option', { value: f.value, title: f.title }, f.name))); if (og.children.length) s.append(og); }
}
// Five have a name of their own: OMKit's film presets, which Studio lists beside the recipes, are called that already (D291)
const OWN_NAMES = { 'Portra 400': 'Soft Warm', 'Portra 160': 'Soft Natural', 'Gold 200': 'Golden Hour', 'Ektar 100': 'Bold Colour', 'Pro 400H': 'Cool Pastel' };
const libName = (f) => OWN_NAMES[f.name] || f.name;
const fromLib = (f) => ({ name: libName(f), hue: [...f.hue], light: [...f.light], sat: [...f.sat], wb: f.wb ? [...f.wb] : null, contrast: f.contrast, sharpness: f.sharpness, shading: f.shading, shadows: f.shadows, midtones: f.midtones, highlights: f.highlights, ...(f.wb_mode ? { wb_mode: f.wb_mode } : {}), ...(f.kelvin ? { kelvin: f.kelvin } : {}) });
// What the release's IMPORT.TXT has (omkit3/modules/cadcolor), its black and white ones as lines
const STARTERS = ['Portra 400', 'Portra 160', 'Gold 200', 'Ektar 100', 'Kodachrome64', 'CineStill800', 'Velvia 50', 'Provia 100F', 'Pro 400H', 'Superia 400'];
const STARTER_BW = ['Neutral: S-Gf400000000000000000000', 'Red Filter: oeV>N00031000000000000000', 'Yellow Sky: nIZwF00000000000000000000', 'Sepia Print: :.y!S0rAc1@@r310000000000', 'Grain Std: t@.(^00if3000000000000000', 'Hard Mono: GdNcb009c4@Si900000000000'];
const starterOwn = () => ({ save: 0, mono: STARTER_BW.map((t) => ({ name: t.split(':')[0], saved: 0, fav: false, mix: '', text: `Caduceus-BW ${t}` })), came: [] });
const starters = (all = library) => STARTERS.map((n) => all.find((f) => f.name === n)).filter(Boolean).map(fromLib);

async function start() {
  try { library = (await (await fetch('films.json')).json()).films; } catch (e) { library = []; }
  if (!load()) { films = starters(); own = starterOwn(); if (!films.length) films = [blank()]; }
  fillLibrary();
  const ss = $('sample'); SAMPLES.forEach(([id, label]) => ss.append(el('option', { value: id }, label))); ss.value = sample;
  ss.onchange = () => loadSample(ss.value);
  $('photo').onchange = (e) => { const file = e.target.files[0]; if (!file) return; const img = new Image(); img.onload = () => { setImage(img); URL.revokeObjectURL(img.src); }; img.src = URL.createObjectURL(file); };
  $('lib').onfocus = fillLibrary;                            // films that came since
  $('lib').onchange = (e) => { const id = Number((/^film (\d+)$/.exec(e.target.value) || [])[1]); if (id) { e.target.value = ''; try { addOn(id); say(''); } catch (err) { say(err.message, true); } return; }
    const f = library.find((x) => x.name === e.target.value); e.target.value = ''; if (!f || films.length >= TARGETS[target].max) return; films.push(fromLib(f)); sel = films.length - 1; drawAll(); say(f.desc); };
  $('target').onchange = (e) => { target = e.target.value; drawAll(); say(lostText().trim()); };
  $('add').onclick = () => { films.push(blank()); sel = films.length - 1; drawAll(); };
  $('dup').onclick = () => { const c = clone(cur()); delete c.file; films.splice(sel + 1, 0, c); sel++; drawAll(); };
  $('del').onclick = () => { films.splice(sel, 1); sel = Math.min(sel, films.length - 1); drawAll(); };
  $('up').onclick = () => { [films[sel - 1], films[sel]] = [films[sel], films[sel - 1]]; sel--; drawAll(); };
  $('down').onclick = () => { [films[sel + 1], films[sel]] = [films[sel], films[sel + 1]]; sel++; drawAll(); };
  $('reset').onclick = () => { const n = cur().name, { start, from } = cur(), own = start === undefined ? from && from.om5 : start; if (own) { films[sel] = { ...CODE.look(CODE.copy(own)), name: n, ...(cur().file ? { file: cur().file } : {}) }; drawAll(); say(`${n}: back to the recipe as it came.`); return; } const lib = library.find((x) => libName(x) === n || x.name === n); films[sel] = lib ? { ...fromLib(lib), name: n } : blank(n); drawAll(); say(lib ? `${n}: back to the library's values.` : `${n}: all values zero.`); };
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
    if ($('code').value.split(/[\r\n]+/).some((s) => s.startsWith('# Film ') && !Films.addLine(s))) throw new Error('The film in this text is not whole. Copy all of it.');
    const notes = CODE.fromText($('code').value); if (!notes.length) throw new Error('No recipe in this text. A code starts with "Caduceus" and has to be complete, in one line.');
    addRecipes(notes, 'Pasted'); $('code').value = ''; $('pastebox').hidden = true;
  } catch (err) { say(err.message, true); } };
  $('copy').onclick = async () => { try {
    const p = nameProblem(cur().name); if (p) throw new Error(p);
    if (cur().only) throw new Error('A black and white or Channel Swap recipe has no code.');
    const film = Films.filmOf(cur()), text = (film && film.line ? `${film.line}\n` : '') + CODE.line(cur());
    try { await navigator.clipboard.writeText(text); say(`The code of ${cur().name} is copied. Anyone can paste it into LookLab.${film && film.line ? ' The film is in it: if it was made from a LUT, share it only if the LUT\'s maker allows that.' : ''}`); }
    catch (err) { $('pastebox').hidden = false; $('code').value = text; $('code').select(); say('Copy the code from the box.'); }
  } catch (err) { say(err.message, true); } };
  $('openbin').onchange = async (e) => { const file = e.target.files[0]; e.target.value = ''; if (!file) return; try { await openAny(file); } catch (err) { say(err.message, true); } };
  $('openbin').onclick = async (e) => {                       // where the page can write the file back
    if (!window.showOpenFilePicker) return;
    e.preventDefault();
    try { const [h] = await window.showOpenFilePicker(), file = await h.getFile(); await openAny(file, h); } catch (err) { if (err.name !== 'AbortError') say(err.message, true); }
  };
  $('starter').onclick = () => { films = starters(); own = starterOwn(); handle = null; sel = 0; drawAll(); say('The starter recipes: ten in colour, six in black and white.'); };
  const v = $('view'), hold = (on) => () => { if (on && tabNow === 'luts') return; showOriginal = on; drawPreview(); };
  v.addEventListener('pointerdown', hold(true)); v.addEventListener('pointerup', hold(false)); v.addEventListener('pointerleave', hold(false));
  document.querySelectorAll('#views button').forEach((b) => { b.onclick = () => show(b.value); });
  LutView.begin(); drawList(); drawEditor(); loadSample(sample);
}
if (typeof document !== 'undefined') start();
if (typeof module !== 'undefined') module.exports = { nameProblem, openFile, fromLib, libName, starters, starterOwn };
