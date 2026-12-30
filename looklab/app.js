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
const MAX_FILMS = 10, NAME_MAX = 12;
// What a save makes: the file's name, how many looks it holds, where it goes
const TARGETS = {
  om5: { file: 'STUDIO.BIN', max: MAX_FILMS, make: (films) => looksBin(films.map(forStudioBin)), put: 'On the SD card, replace the one in OMKIT/CADCOLOR.',
    hint: 'For the current release of Caduceus for OM-5. Put it in the folder OMKIT/CADCOLOR, over the one there. It swaps the built-in colour recipes; the ones you saved on the camera stay, but favourite marks on built-in ones are cleared.' },
  recipes: { file: 'RECIPES.TXT', max: 32, make: CODE.recipesTxt, put: 'On the SD card: OMKIT/CADCOLOR.',
    hint: 'Whole recipes with every setting Studio has, for the release after v0.3.0-alpha1. Put it in the folder OMKIT/CADCOLOR, where it goes before every other look file. It swaps the built-in colour recipes; the ones you saved on the camera stay, but favourite marks on built-in ones are cleared.' },
  om3: { file: 'FILMS.BIN', max: 20, make: BANK.filmsBin, put: 'OM-3: OM3MOD. OM-5: OM3MOD too, or OMKIT/CADCOLOR.',
    hint: 'The same file for both cameras, with all the settings. OM-3: the folder OM3MOD (Caduceus for OM-3 v0.41 or later). OM-5 (a release after v0.3.0-alpha1): it is read there too, so one card does for both; or put it in OMKIT/CADCOLOR, which goes before OM3MOD and STUDIO.BIN.' },
  ep7: { file: 'LOOKS.BIN', max: 32, make: BANK.ep7Bin, put: 'E-P7: EP7MOD. OM-5: EP7MOD too, or OMKIT/CADCOLOR.',
    hint: 'The same file for both cameras. E-P7: the folder EP7MOD. OM-5 (a release after v0.3.0-alpha1): it is read there too, so one card does for both; or put it in OMKIT/CADCOLOR, which goes before EP7MOD and STUDIO.BIN.' },
};
const RANGE = { hue: 7, light: 7, sat: 5, wb: 7, contrast: 2, sharpness: 2, shading: 5, tone: 7 };
const SAMPLES = [['frames', 'Picture frames'], ['portrait', 'Portrait'], ['taxi', 'Yellow taxi'], ['meadow', 'Mountain meadow'], ['ocean', 'Harbour']];
const STORE = 'caduceus-om5-looklab/1';

// ---------------------------------------------------------------- films and the STUDIO.BIN file (the same format as LOOKS.BIN) (docs/FORMATS.md)
const blank = (name = 'New film') => ({ name, hue: Array(12).fill(0), light: Array(12).fill(0), sat: Array(12).fill(0), wb: null,
  contrast: 0, sharpness: 0, shading: 0, shadows: 0, midtones: 0, highlights: 0 });
const clone = (f) => JSON.parse(JSON.stringify(f));

const CRC = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
function crc32(b) { let c = 0xffffffff; for (const x of b) c = CRC[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; }

function nameProblem(name) {
  if (!name.length) return 'The name is empty.';
  if (name !== name.trim()) return 'No spaces at the start or end.';
  if (name.length > NAME_MAX) return `At most ${NAME_MAX} characters (${name.length}).`;
  if (!/^[\x20-\x7e]+$/.test(name)) return 'Plain letters, digits, spaces and punctuation only.';
  if (name.includes('@')) return 'Use a name without @; the camera treats it as a display command.';
  return null;
}

const WB_MODES = ['camera', 'auto', 'daylight', 'shade', 'cloudy', 'kelvin'];   // card/mklooks.py, recipemix.h
const KELVINS = [2000, 2050, 2100, 2150, 2200, 2250, 2300, 2350, 2400, 2450, 2500, 2550, 2600, 2650, 2700, 2750, 2800, 2900,
  3000, 3100, 3200, 3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4200, 4400, 4600, 4800, 5000, 5200, 5400, 5600, 5800,
  6000, 6200, 6400, 6600, 6800, 7000, 7400, 7800, 8200, 8600, 9000, 9400, 9800, 10000, 11000, 12000, 13000, 14000];

function looksBin(films) {
  if (films.length < 1 || films.length > MAX_FILMS) throw new Error(`1 to ${MAX_FILMS} films`);
  const out = new Uint8Array(32 + 80 * films.length), dv = new DataView(out.buffer);
  out.set([0x4f, 0x4d, 0x35, 0x46]);                         // 'OM5F'
  dv.setUint32(4, out.length, true); dv.setUint16(12, 1, true); dv.setUint16(14, films.length, true);
  films.forEach((f, k) => {
    f = { ...blank(), ...f };
    for (const key of ['hue', 'light', 'sat']) if (!Array.isArray(f[key]) || f[key].length !== 12) throw new Error(`${key} needs 12 values`);
    if (f.wb !== null && (!Array.isArray(f.wb) || f.wb.length !== 2)) throw new Error('WB needs two values');
    const p = nameProblem(f.name); if (p) throw new Error(`${f.name || 'Look ' + (k + 1)}: ${p}`);
    const o = 32 + 80 * k, put = (at, v, n) => { if (!Number.isInteger(v) || Math.abs(v) > n) throw new Error(`${f.name}: a value is out of range`); dv.setInt8(o + at, v); };
    for (let i = 0; i < 12; i++) { put(i, f.hue[i], RANGE.hue); put(12 + i, f.light[i], RANGE.light); put(24 + i, f.sat[i], RANGE.sat); }
    if (f.wb) { dv.setInt8(o + 36, 1); put(37, f.wb[0], RANGE.wb); put(38, f.wb[1], RANGE.wb); }
    if (f.wb_mode != null) {                                  // R5-3: Studio's WB mode for the look (bytes 39, 40)
      const m = WB_MODES.indexOf(f.wb_mode); if (m < 0) throw new Error(`${f.name}: unknown WB mode`);
      dv.setInt8(o + 39, m + 1);
      if (f.wb_mode === 'kelvin') { const k = KELVINS.indexOf(f.kelvin); if (k < 0) throw new Error(`${f.name}: not a camera Kelvin step`); dv.setInt8(o + 40, k - 35); }
    } else if (f.kelvin != null) throw new Error(`${f.name}: Kelvin needs the Kelvin WB mode`);
    put(41, f.contrast, RANGE.contrast); put(42, f.sharpness, RANGE.sharpness); put(43, f.shading, RANGE.shading);
    put(44, f.shadows, RANGE.tone); put(45, f.midtones, RANGE.tone); put(46, f.highlights, RANGE.tone);
    for (let i = 0; i < f.name.length; i++) out[o + 64 + i] = f.name.charCodeAt(i);
  });
  dv.setUint32(8, crc32(out.subarray(12)), true);
  return out;
}

// A look as STUDIO.BIN can hold it: its own settings, the rest left behind
function forStudioBin(f) { return { ...fromLib(f), sharpness: Math.max(-RANGE.sharpness, f.sharpness) }; }

function readLooks(buf) {
  const b = new Uint8Array(buf), dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
  if (b.length < 112 || String.fromCharCode(...b.subarray(0, 4)) !== 'OM5F') throw new Error('This is not a look file from Caduceus for OM-5, OM-3 or E-P7.');
  const n = dv.getUint16(14, true);
  if (dv.getUint32(4, true) !== b.length || dv.getUint16(12, true) !== 1 || n < 1 || n > MAX_FILMS || b.length !== 32 + 80 * n) throw new Error('The file is damaged (length).');
  if (dv.getUint32(8, true) !== crc32(b.subarray(12))) throw new Error('The file is damaged (checksum).');
  const films = [];
  for (let k = 0; k < n; k++) {
    const o = 32 + 80 * k, g = (at) => dv.getInt8(o + at), arr = (at) => Array.from({ length: 12 }, (_, i) => g(at + i));
    if (g(36) !== 0 && g(36) !== 1) throw new Error('Invalid WB flag');
    if (Math.abs(g(37)) > 7 || Math.abs(g(38)) > 7) throw new Error('Invalid WB shift');
    for (let i = 0; i < NAME_MAX; i++) {
      const c = b[o + 64 + i];
      if (c && (c < 32 || c > 126 || c === 64)) throw new Error('Invalid name byte');
    }
    let name = ''; for (let i = 0; i < NAME_MAX && b[o + 64 + i]; i++) name += String.fromCharCode(b[o + 64 + i]);
    films.push({ name, hue: arr(0), light: arr(12), sat: arr(24), wb: g(36) ? [g(37), g(38)] : null, contrast: g(41), sharpness: g(42), shading: g(43),
      shadows: g(44), midtones: g(45), highlights: g(46) });
    const m = g(39) - 1, ks = KELVINS[g(40) + 35];             // R5-3: kept when valid, else left out (Daylight)
    if (m >= 0 && m < WB_MODES.length && (WB_MODES[m] !== 'kelvin' || ks)) {
      films[k].wb_mode = WB_MODES[m]; if (WB_MODES[m] === 'kelvin') films[k].kelvin = ks;
    }
  }
  looksBin(films); // Validate every imported value before it enters the editor.
  return films;
}

// ---------------------------------------------------------------- state
const $ = (id) => document.getElementById(id);
const el = (tag, attrs = {}, ...kids) => { const e = document.createElement(tag); for (const [k, v] of Object.entries(attrs)) { if (k === 'class') e.className = v; else if (k.startsWith('on')) e.addEventListener(k.slice(2), v); else if (v !== false && v != null) e.setAttribute(k, v); } for (const c of kids) e.append(c); return e; };
let library = [], films = [], sel = 0, tab = 'sat', srcData = null, showOriginal = false, sample = 'frames', target = 'om5';

function save() { try { localStorage.setItem(STORE, JSON.stringify({ films, sel, sample, target })); } catch (e) { /* private mode */ } }
function load() { try { const s = JSON.parse(localStorage.getItem(STORE)); if (s && Array.isArray(s.films) && s.films.length) { films = s.films; sel = Math.min(s.sel | 0, films.length - 1); sample = s.sample || sample; target = TARGETS[s.target] ? s.target : target; return true; } } catch (e) { /* none */ } return false; }
const cur = () => films[sel];
const sgn = (v) => (v > 0 ? '+' + v : v === 0 ? '±0' : String(v));
function say(text, bad) { const m = $('msg'); m.textContent = text; m.className = bad ? 'msg bad' : 'msg'; }

// ---------------------------------------------------------------- views
function drawList() {
  const ul = $('films'); ul.replaceChildren();
  films.forEach((f, k) => {
    ul.append(el('li', { class: k === sel ? 'on' : '', onclick: () => { sel = k; drawAll(); } },
      el('span', { class: 'num' }, String(k + 1)), el('span', { class: 'nm' }, f.name || '(no name)')));
  });
  const { max, file, hint } = TARGETS[target];
  $('count').textContent = `${films.length} of ${max}`;
  $('add').disabled = $('dup').disabled = films.length >= max;
  $('target').value = target; $('savebin').textContent = `Save ${file}`; $('where').textContent = hint;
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
  const name = el('input', { type: 'text', value: f.name, maxlength: NAME_MAX, id: 'name', 'aria-label': 'Look name',
    oninput: () => { f.name = name.value; const p = nameProblem(f.name); say(p || '', !!p); drawList(); save(); } });
  ed.append(el('div', { class: 'namerow' }, el('label', { for: 'name' }, 'Name'), name, el('span', { class: 'hint' }, `${NAME_MAX} characters`)));
  if (f.only) ed.append(el('p', { class: 'hint' }, f.only === 'ep7' ? 'A black and white look: only an E-P7 file can hold it, and the preview shows it in colour.' : 'A look with a Channel Swap: only an OM-3 file can hold it, and the preview does not show the swap.'));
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
  ed.append(el('h3', {}, 'White balance shift'), el('label', { class: 'check', for: 'wbon' }, on, ' This look sets the A/B and G/M shift (otherwise the camera sets both to 0)'));
  if (f.wb) ed.append(el('div', { class: 'grid' }, slider('A/B (amber +)', () => f.wb[0], (v) => { f.wb[0] = v; }, RANGE.wb), slider('G/M (green +)', () => f.wb[1], (v) => { f.wb[1] = v; }, RANGE.wb)));
  {   // R5-3: the WB mode Studio applies with this look (OMKit's Studio only; the camera's own list ignores it)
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

// The settings the OM-3's and E-P7's files have and STUDIO.BIN has not
function drawMore(f, ed) {
  const more = Object.keys(BANK.MORE).some((k) => f[k] != null && JSON.stringify(f[k]) !== JSON.stringify(BANK.MORE[k]));
  if (target === 'om5' && !more) return;
  const row = (label, key, n, lo) => slider(label, () => f[key] || 0, (v) => { f[key] = v; }, n, '', lo);
  ed.append(el('h3', {}, 'More settings'), el('p', { class: 'hint' }, 'In every file but STUDIO.BIN. The preview does not show them.'));
  const grid = el('div', { class: 'grid' }, row('Blacks', 'blacks', 7), row('Whites', 'whites', 7), row('Glow', 'glow', 5, 0), row('Halation', 'halation', 5, 0), row('Clarity', 'clarity', 5, target === 'recipes' || f.clarity < 0 ? -5 : 0), row('Grain', 'grain', 3, 0), ...(target === 'recipes' ? [row('Border (black to white)', 'border', 5)] : []));
  const iso = el('select', { id: 'iso', onchange: () => { f.iso = Number(iso.value); changed(); } });
  for (const n of [0, ...BANK.ISO_LIST]) { const o = el('option', { value: n }, n ? `ISO ${n}` : "None (the camera's stays)"); if ((f.iso || 0) === n) o.selected = true; iso.append(o); }
  ed.append(grid, el('label', { for: 'iso' }, 'ISO for photos ', iso), el('p', { class: 'hint' }, 'The camera changes to it with this look and back to yours after it. For the OM-3 and the OM-5; the OM-5 goes from L64 to 25600 and takes the nearest it has.'));
  const split = (at) => (v) => { f.split = [...(f.split || BANK.MORE.split)]; f.split[at] = v; };
  for (const [label, at] of [['Shadows', 0], ['Highlights', 2]]) {
    const c = el('select', { 'aria-label': `${label} tint colour`, onchange: () => { split(at)(Number(c.value)); changed(); } });
    SECTORS.forEach((s, i) => { const o = el('option', { value: i }, s); if ((f.split || BANK.MORE.split)[at] === i) o.selected = true; c.append(o); });
    ed.append(el('label', { class: 'check' }, `${label} tint `, c), slider(`${label} tint`, () => (f.split || BANK.MORE.split)[at + 1], split(at + 1), 10, '', 0));
  }
  ed.append(row('Tint balance', 'balance', 5));
  const kept = [(f.rgb || []).some(Boolean) && 'RGB curves', (f.mix || []).some(Boolean) && 'a colour mix'].filter(Boolean);
  if (kept.length) ed.append(el('p', { class: 'hint' }, `This look also has ${kept.join(' and ')}. LookLab keeps them as they are.`));
  const n = f.from && f.from.om5;
  if (!n) return;
  const only = [n.film && `the film preset ${CODE.FILMS[n.film] || 'of a file OMKit does not come with'} as its base`, n.curve.length && 'a tone curve', n.grade.some(Boolean) && 'a colour grade', n.tints[3] && 'a midtone tint',
    n.gnd[0] && 'a graduated ND', n.art.some(Boolean) && 'an art effect'].filter(Boolean);
  if (only.length) ed.append(el('p', { class: 'hint' }, `This recipe also has ${only.join(', ').replace(/, ([^,]*)$/, ' and $1')}. The preview does not show ${only.length > 1 ? 'them' : 'it'}, and only RECIPES.TXT holds ${only.length > 1 ? 'them' : 'it'}.`));
}

// What a photo from an earlier card did not say, for the message
function missingText(n) {
  if (n.later) return ' It was made with a newer Caduceus: settings this LookLab does not know are left out.';
  if (!n.whole) return ` This photo names only the colour settings: ${n.hasCells ? '' : 'saturation, contrast, tone, '}sharpness, white balance mode and effects are not in it.`;
  return n.hasCells ? '' : ' Its recipe was too long for the photo: saturation, contrast and tone are not in it.';
}
// Recipes from photos or pasted text, after the looks that are there
function addRecipes(notes, from) {
  if (target === 'om5') target = 'recipes';
  const room = TARGETS[target].max - films.length;
  if (notes.length > room) { drawAll(); throw new Error(`${TARGETS[target].file} holds ${TARGETS[target].max} looks: remove ${notes.length - room} first.`); }
  notes.forEach((n) => films.push(CODE.look(n)));
  sel = films.length - 1; drawAll();
  say(`${from}: ${notes.length > 1 ? `${notes.length} recipes` : cur().name} added.${notes.length === 1 ? missingText(notes[0]) : ''}`);
}

// What the looks lose in the file being saved, for the message under the button
function lostText() {
  const all = {};
  films.forEach((f) => (BANK.lost(f, target) || []).forEach((w) => { (all[w] = all[w] || []).push(f.name); }));
  const parts = Object.entries(all).map(([what, names]) => `${what} (${names.length > 3 ? `${names.length} looks` : names.join(', ')})`);
  return parts.length ? ` Not in this file: ${parts.join('; ')}.` : '';
}
function saveFile() {
  const { file, max, make, put } = TARGETS[target], out = films.filter((f) => !BANK.lost(f, target)).map((f) => f.name);
  if (out.length) throw new Error(`${out.join(', ')}: ${target === 'ep7' ? 'a Channel Swap look is for the OM-3 only' : target === 'om3' ? 'a black and white look is for the E-P7 only' : 'black and white and Channel Swap looks are for their own camera only'}. Remove ${out.length > 1 ? 'them' : 'it'} first.`);
  if (films.length > max) throw new Error(`${file} holds ${max} looks: remove ${films.length - max} first.`);
  for (const f of films) { const p = nameProblem(f.name); if (p) throw new Error(`${f.name || 'A look'}: ${p}`); }
  const b = make(films); download(b, file);
  say(`${file} saved (${films.length} looks, ${b.length} bytes). ${put} If your browser added a number to the name, rename it to ${file}.${lostText()}`);
}
function openFile(buf) {
  if (/^(\xef\xbb\xbf)?(#|Caduceus[ :])/.test(String.fromCharCode(...new Uint8Array(buf).subarray(0, 16)))) {
    const notes = CODE.fromText(new TextDecoder().decode(buf));
    if (!notes.length) throw new Error('There are no recipes in this file.');
    return { films: notes.map(CODE.look), camera: 'recipes', dropped: false };
  }
  const other = BANK.readBank(buf);
  if (!other) return { films: readLooks(buf), camera: 'om5' };
  if (!other.films.length) throw new Error('There are no looks in this file.');
  return other;
}

let pending = 0;
function drawPreview() {
  if (!srcData) return;
  cancelAnimationFrame(pending);
  pending = requestAnimationFrame(() => {
    const c = $('view'), ctx = c.getContext('2d');
    if (showOriginal) { ctx.putImageData(srcData, 0, 0); return; }
    const out = ctx.createImageData(srcData.width, srcData.height); render(srcData, out, cur()); ctx.putImageData(out, 0, 0);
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
function loadSample(id) { sample = id; const img = new Image(); img.onload = () => setImage(img); img.src = `samples/${id}.jpg`; save(); }

function download(bytes, name) { const a = el('a', { href: URL.createObjectURL(new Blob([bytes], { type: 'application/octet-stream' })), download: name }); document.body.append(a); a.click(); setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 500); }

function fillLibrary() {
  const s = $('lib'); s.replaceChildren(el('option', { value: '' }, 'Add a look from the library…'));
  const groups = { neg: 'Colour negative', slide: 'Slide film', fuji: 'Fujifilm simulations', instant: 'Instant film', print: 'Cinema print' };
  for (const [g, label] of Object.entries(groups)) { const og = el('optgroup', { label }); library.filter((f) => f.group === g).forEach((f) => og.append(el('option', { value: f.name, title: f.desc }, f.name))); if (og.children.length) s.append(og); }
}
const fromLib = (f) => ({ name: f.name, hue: [...f.hue], light: [...f.light], sat: [...f.sat], wb: f.wb ? [...f.wb] : null, contrast: f.contrast, sharpness: f.sharpness, shading: f.shading, shadows: f.shadows, midtones: f.midtones, highlights: f.highlights, ...(f.wb_mode ? { wb_mode: f.wb_mode } : {}), ...(f.kelvin ? { kelvin: f.kelvin } : {}) });   // no more than STUDIO.BIN holds

async function start() {
  try { library = (await (await fetch('films.json')).json()).films; } catch (e) { library = []; }
  const starter = ['Portra 400', 'Portra 160', 'Gold 200', 'Ektar 100', 'Kodachrome64', 'CineStill800', 'Velvia 50', 'Provia 100F', 'Pro 400H', 'Superia 400'];
  if (!load()) { films = starter.map((n) => library.find((f) => f.name === n)).filter(Boolean).map(fromLib); if (!films.length) films = [blank()]; }
  fillLibrary();
  const ss = $('sample'); SAMPLES.forEach(([id, label]) => ss.append(el('option', { value: id }, label))); ss.value = sample;
  ss.onchange = () => loadSample(ss.value);
  $('photo').onchange = (e) => { const file = e.target.files[0]; if (!file) return; const img = new Image(); img.onload = () => { setImage(img); URL.revokeObjectURL(img.src); }; img.src = URL.createObjectURL(file); };
  $('lib').onchange = (e) => { const f = library.find((x) => x.name === e.target.value); e.target.value = ''; if (!f || films.length >= TARGETS[target].max) return; films.push(fromLib(f)); sel = films.length - 1; drawAll(); say(f.desc); };
  $('target').onchange = (e) => { target = e.target.value; drawAll(); say(lostText().trim()); };
  $('add').onclick = () => { films.push(blank()); sel = films.length - 1; drawAll(); };
  $('dup').onclick = () => { const c = clone(cur()); films.splice(sel + 1, 0, c); sel++; drawAll(); };
  $('del').onclick = () => { films.splice(sel, 1); sel = Math.min(sel, films.length - 1); drawAll(); };
  $('up').onclick = () => { [films[sel - 1], films[sel]] = [films[sel], films[sel - 1]]; sel--; drawAll(); };
  $('down').onclick = () => { [films[sel + 1], films[sel]] = [films[sel], films[sel + 1]]; sel++; drawAll(); };
  $('reset').onclick = () => { const n = cur().name, own = cur().from && cur().from.om5; if (own) { films[sel] = { ...CODE.look(own), name: n }; drawAll(); say(`${n}: back to the recipe as it came.`); return; } const lib = library.find((x) => x.name === n); films[sel] = lib ? fromLib(lib) : blank(n); drawAll(); say(lib ? `${n}: back to the library's values.` : `${n}: all values zero.`); };
  $('savebin').onclick = () => { try { saveFile(); } catch (e) { say(e.message, true); } };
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
    if (cur().only) throw new Error('A black and white or Channel Swap look has no recipe code.');
    const text = CODE.line(cur());
    try { await navigator.clipboard.writeText(text); say(`The code of ${cur().name} is copied. Anyone can paste it into LookLab.`); }
    catch (err) { $('pastebox').hidden = false; $('code').value = text; $('code').select(); say('Copy the code from the box.'); }
  } catch (err) { say(err.message, true); } };
  $('openbin').onchange = async (e) => { const file = e.target.files[0]; e.target.value = ''; if (!file) return; try {
    const got = openFile(await file.arrayBuffer()); films = got.films; target = got.camera; sel = 0; drawAll();
    say(`${file.name}: ${films.length} looks opened${{ om5: '', recipes: ' from RECIPES.TXT', om3: ' from an OM-3 file', ep7: ' from an E-P7 file' }[target]}.`); } catch (err) { say(err.message, true); } };
  $('starter').onclick = () => { films = starter.map((n) => library.find((f) => f.name === n)).filter(Boolean).map(fromLib); sel = 0; drawAll(); say('The ten starter looks.'); };
  const v = $('view'), hold = (on) => () => { showOriginal = on; drawPreview(); };
  v.addEventListener('pointerdown', hold(true)); v.addEventListener('pointerup', hold(false)); v.addEventListener('pointerleave', hold(false));
  drawList(); drawEditor(); loadSample(sample);
}
if (typeof document !== 'undefined') start();
if (typeof module !== 'undefined') module.exports = { looksBin, readLooks, forStudioBin, crc32, blank, nameProblem };
