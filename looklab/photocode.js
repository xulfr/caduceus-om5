// The recipe in a photo from Caduceus for OM-5 (docs/FORMATS.md, "The recipe in a photo"): the camera writes the line
//     Caduceus Portra 400: <code>
// into the EXIF User Comment of each JPEG and ORF. Read here from the photo or from pasted text, and written for a line to
// pass on and for RECIPES.TXT, the file Studio keeps every recipe in. The camera's side of the same text is
// omkit3/modules/cadcolor/photonote.c; the tables below are its own, in the same order.
'use strict';

(function (root) {
const TAG = 'Caduceus', NAME_MAX = 12, IN_PHOTO = 108, IN_LINE = 128, READ_BYTES = 84, KELVIN_0 = 35;
const DIGITS = '0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-:+=^!/*?&<>()[]{}@%$#';
const WB = ['camera', 'auto', 'daylight', 'shade', 'cloudy', 'kelvin'];
const BANK = typeof module !== 'undefined' ? require('./bank.js') : LookBank;

const run = (n, at = 0, step = 1) => Array.from({ length: n }, (_, i) => at + i * step);
// Groups, each behind one bit that says whether any of it is set: [field, its places, lowest, highest, bits]
const TABLES = [
  [['hue', run(12), -7, 7, 4]], [['light', run(12), -7, 7, 4]], [['mix', run(6), -7, 7, 4]],
  [['tints', [0, 2, 4], 0, 11, 4], ['tints', [1, 3, 5], 0, 10, 4], ['balance', [0], -5, 5, 4]],
  [['bw', [0, 1], -7, 7, 4]], [['shift', [0, 1], -7, 7, 4]], [['base', [0, 1], 0, 3, 2], ['base', [2], 0, 10, 4]],
  [['rgb', run(15), -10, 10, 5]],
  [['grade', [0, 1, 2], -1, 1, 2], ['grade', [3, 4, 5], -10, 10, 5], ['grade', [6], -5, 5, 4], ['grade', [7], 0, 35, 6], ['grade', [8], 0, 10, 4], ['grade', [9], -10, 10, 5]],
  [['cells', run(12), -5, 5, 4], ['cells', [12], -2, 2, 3], ['cells', [13, 14, 15], -7, 7, 4]],
];
const REST = [
  [['wb', [0], 0, 5, 3], ['wb', [1], -35, 20, 6]], [['sharp', [0], -5, 2, 3]],
  [['optics', [0, 3], 0, 5, 3], ['optics', [1, 2], -2, 2, 3], ['optics', [4, 5], -2, 2, 3]],
  [['grain', [0, 1], 0, 3, 2], ['grain', [2], 0, 10, 4]], [['effect', [0, 1], -5, 5, 4]],
  [['gnd', [0], -3, 3, 3], ['gnd', [1], -10, 10, 5], ['gnd', [2], 0, 2, 2], ['gnd', [3], -9, 9, 5]],
  [['art', [0, 1], 0, 5, 3], ['art', [2], 0, 7, 3]],
  [['border', [0], -5, 5, 4]], [['iso', [0], 0, 24, 5]],
  [['zero', [0], 0, 1, 1]],                                  // a white balance shift is set, to 0 and 0
  [['csat', [0], -20, 10, 5], ['parts', [0], 0, 15, 4], ['cut', [0], 0, 1, 1]],   // Saturation x 5 %, the film's parts given up; the rest left out of a photo
];
const NONE = { slot: 1, whole: true, later: false, hue: 12, light: 12, mix: 6, tints: 6, balance: 1, bw: 2, shift: 2, base: 3, rgb: 15, grade: 10, cells: 16,
  wb: 2, sharp: 1, optics: 6, grain: 3, effect: 2, gnd: 4, art: 3, border: 1, iso: 1, zero: 1, csat: 1, parts: 1, cut: 1, film: 0, curve: [] };
const empty = () => ({ name: '', ...Object.fromEntries(Object.entries(NONE).map(([k, v]) => [k, typeof v === 'number' && !['slot', 'film'].includes(k) ? Array(v).fill(0) : Array.isArray(v) ? [] : v])) });

function crc32(bytes) {
  let c = 0xffffffff;
  for (const x of bytes) { c ^= x; for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xedb88320 : c >>> 1; }
  return (c ^ 0xffffffff) >>> 0;
}
const chars = (s) => [...s].map((c) => c.charCodeAt(0));
function sum(name, bytes) {
  const c = (Math.imul(crc32(chars(name)), 31) + crc32(bytes.slice(2))) >>> 0;
  return (c ^ (c >>> 16)) & 0xffff;
}
// "Name: code" around some bytes, with their check sum in front; and back
function sealed(name, bytes) {
  const b = [0, 0, ...bytes], s = sum(name, b); b[0] = s >> 8; b[1] = s & 255;
  let code = '';
  for (let i = 0; i < b.length; i += 4) {
    const m = Math.min(4, b.length - i); let v = 0, g = '';
    for (let k = 0; k < 4; k++) v = v * 256 + (b[i + k] || 0);
    for (let k = 0; k < 5; k++) { g = DIGITS[v % 85] + g; v = Math.floor(v / 85); }
    code += g.slice(0, m + 1);
  }
  return `${name}: ${code}`;
}
function opened(name, code, most) {                          // the bytes with the sum's two in front, or null
  const b = [];
  for (let at = 0; at < code.length; at += 5) {
    const g = code.slice(at, at + 5); let v = 0;
    if (g.length < 2) return null;
    for (let k = 0; k < 5; k++) { const d = k < g.length ? DIGITS.indexOf(g[k]) : 84; if (d < 0) return null; v = v * 85 + d; }
    if (v > 0xffffffff) return null;
    for (let k = 0; k + 1 < g.length; k++) b.push(Math.floor(v / 2 ** (24 - 8 * k)) & 255);
  }
  return b.length < 3 || b.length > most || sum(name, b) !== b[0] * 256 + b[1] ? null : b;
}
function unsealed(text, most) {                              // { name, bytes } or null
  const m = new RegExp(`^(.{1,${NAME_MAX}}): ([^ ]+) *$`).exec(text), b = m && opened(m[1], m[2], most);
  return b && { name: m[1], bytes: Uint8Array.from(b.slice(2)) };
}
const curveOk = (c) => !c.length || (c.length >= 2 && c.length <= 8 && c.every((p, i) => !i || p[0] > c[i - 1][0]));

// One line, from "Caduceus" on: the note, or null where it is not a whole one of ours
function readNote(line) {
  const m = new RegExp(`^${TAG} (?:(.{1,${NAME_MAX}}))?: ([^ ]+) *$`).exec(line) || new RegExp(`^${TAG}(): ([^ ]+) *$`).exec(line);
  if (!m) return null;
  const name = m[1] || '', b = opened(name, m[2], READ_BYTES); if (!b) return null;
  let at = 16; const end = 8 * b.length;
  const get = (n) => { let v = 0; for (; n--; at++) v = v * 2 + (at < end ? (b[at >> 3] >> (7 - (at & 7))) & 1 : 0); return v; };
  const n = empty(); n.name = name;
  const groups = (list) => list.every((group) => !get(1) || group.every(([f, places, lo, hi, bits]) => places.every((p) => { const v = get(bits) + lo; n[f][p] = v; return v <= hi; })));
  if (get(1) !== 1) return null;                             // another layout
  n.slot = get(2);
  if (!groups(TABLES)) return null;
  if (get(1)) n.film = get(32);
  if (get(1)) { const c = get(3) + 1; n.curve = Array.from({ length: c }, () => [get(8), get(8)]); }
  if (at > end || !curveOk(n.curve)) return null;
  n.whole = get(1) === 1; n.hasCells = !n.whole && (n.film !== 0 || n.slot === 0);
  if (n.whole) { n.hasCells = get(1) === 0; if (!groups(REST)) return null; if (n.cut[0]) { n.cut[0] = 0; n.whole = false; } }
  while (at < end) if (get(1)) n.later = true;               // a later firmware's settings
  return n;
}

// The line for a note, always with everything
function writeNote(n) {
  const bits = [], put = (v, k) => { while (k--) bits.push(Math.floor(v / 2 ** k) & 1); };
  const groups = (list) => list.forEach((group) => {
    const any = group.some(([f, places]) => places.some((p) => n[f][p]));
    put(any ? 1 : 0, 1);
    group.forEach(([f, places, lo, hi, k]) => places.forEach((p) => {
      const v = n[f][p]; if (!Number.isInteger(v) || v < lo || v > hi) throw new Error(`${n.name}: a value is out of range`);
      if (any) put(v - lo, k);
    }));
  });
  if (!curveOk(n.curve)) throw new Error(`${n.name}: a bad tone curve`);
  put(1, 1); put(n.slot, 2); groups(TABLES);
  put(n.film ? 1 : 0, 1); if (n.film) put(n.film, 32);
  put(n.curve.length ? 1 : 0, 1); if (n.curve.length) { put(n.curve.length - 1, 3); n.curve.flat().forEach((v) => put(v, 8)); }
  put(1, 1); put(0, 1); groups(REST);
  const b = [0, 0]; for (let i = 0; i < bits.length; i += 8) b.push(Array.from({ length: 8 }, (_, k) => bits[i + k] || 0).reduce((v, x) => v * 2 + x, 0));
  return `${TAG}${n.name ? ' ' : ''}${sealed(n.name, b.slice(2))}`;
}

// ---------------------------------------------------------------- a note as a look of LookLab's, and back
const half = (v) => (v < 0 ? -Math.floor(-v / 2 + 0.5) : Math.floor(v / 2 + 0.5)) || 0;
function settings(n) {
  const c = n.cells, f = { hue: [...n.hue], light: [...n.light], sat: c.slice(0, 12), wb: n.shift.some(Boolean) || n.zero[0] ? [...n.shift] : null, contrast: c[12], sharpness: n.sharp[0], shading: n.effect[1],
    shadows: c[15], midtones: c[14], highlights: c[13], wb_mode: WB[n.wb[0]], blacks: n.bw[0], whites: n.bw[1], balance: n.balance[0], glow: n.optics[3], clarity: n.effect[0], halation: n.optics[0],
    grain: n.grain[0], split: [n.tints[0], n.tints[1], n.tints[4], n.tints[5]], rgb: n.rgb.map(half), mix: [...n.mix], border: n.border[0], csat: n.csat[0],
    iso: n.iso[0] ? BANK.ISO_LIST[n.iso[0] - 1] : 0 };          // the camera's L64, its first, is the L80 of the list
  if (f.wb_mode === 'kelvin') f.kelvin = BANK.KELVINS[n.wb[1] + KELVIN_0];
  return f;
}
const copy = (v) => JSON.parse(JSON.stringify(v));
const look = (n) => ({ name: n.name.replace(/@/g, '?').trim() || 'From a photo', ...settings(n), from: { om5: n } });

function note(f) {
  const base = f.from && f.from.om5, n = base ? copy(base) : empty(), was = base ? settings(base) : {};
  f = { ...BANK.MORE, wb_mode: 'daylight', ...f };
  const set = (key, to) => { if (!base || JSON.stringify(was[key]) !== JSON.stringify(f[key])) to(f[key]); };   // a setting nobody changed stays as it was
  n.name = f.name; n.slot = 1; n.whole = true; n.hasCells = true; n.later = false;
  n.hue = [...f.hue]; n.light = [...f.light]; n.cells = [...f.sat, f.contrast, f.highlights, f.midtones, f.shadows]; n.shift = f.wb ? [...f.wb] : [0, 0]; n.zero = [f.wb && !f.wb.some(Boolean) ? 1 : 0];
  n.sharp = [f.sharpness]; n.effect = [f.clarity, f.shading]; n.bw = [f.blacks, f.whites]; n.balance = [f.balance]; n.mix = [...f.mix]; n.grain[0] = f.grain;
  n.border = [f.border]; n.csat = [f.csat]; set('iso', (v) => { n.iso = [Math.min(24, BANK.ISO_LIST.indexOf(v) + 1)]; });
  n.optics[0] = f.halation; n.optics[3] = f.glow;
  set('split', (s) => { n.tints[0] = s[1] ? s[0] : 0; n.tints[1] = s[1]; n.tints[4] = s[3] ? s[2] : 0; n.tints[5] = s[3]; });
  set('rgb', (v) => { n.rgb = v.map((x) => Math.max(-10, Math.min(10, 2 * x))); });                             // as lookbank.c: the OM-3's step is two of ours
  const om3 = f.from && f.from.om3 && f.from.om3.curve;
  if (om3 && f.halation && om3[14] & 0x80) n.optics[1] = [0, -1, 0, 1][(om3[14] >> 5) & 3];
  n.wb[0] = Math.max(0, WB.indexOf(f.wb_mode));
  if (f.wb_mode === 'kelvin') n.wb[1] = BANK.KELVINS.indexOf(f.kelvin) - KELVIN_0; else if (!base) n.wb[1] = 0;
  return n;
}
const line = (f) => writeNote(note(f));

// ---------------------------------------------------------------- RECIPES.TXT, the camera's own file (omkit3/modules/cadcolor/recfile.h; docs/FORMATS.md):
//     # Caduceus recipes 1, save 41          the format (2 with films in it), the camera's last save
//     # Film Teal look: <code>             the tables a recipe below is made on (filmpack.js)
//     # Favourites<tab>Recipe: Gold      Studio's groups, and what it did with its films: kept, with the recipes' new names
//     # As it came Caduceus Teal: <code> what Restore in Studio goes back to
//     41* Caduceus Portra 400: <code>        the save it was changed in, * a favourite
//     + <code>                               what Studio mixed the recipe above from
//     Caduceus-BW Red Filter: <code>         black and white: Studio's alone, kept as it is
//     # End: 3 recipes
// A recipe nobody changed goes back as the line it came as, so the camera sees what is its own
const FORMAT = 2, RECIPES_MAX = 100, FILM_TAG = '# Film ', CAME_TAG = '# As it came ';
const KEPT = /^# (Favourites|Group [^\t]+|Off the lists|Edited films)(\t|$)/;
// Those lines with the names the recipes have now
function keptLines(kept, looks) {
  const now = new Map(looks.filter((f) => f.file && f.file.name && f.file.name !== f.name).map((f) => [f.file.name, f.name]));
  return kept.map((s) => {
    if (!now.size) return s;
    if (!s.startsWith(CAME_TAG)) return s.split('\t').map((c) => (c.startsWith('Recipe: ') && now.has(c.slice(8)) ? `Recipe: ${now.get(c.slice(8))}` : c)).join('\t');
    const n = readNote(s.slice(CAME_TAG.length));
    return n && now.has(n.name) ? CAME_TAG + writeNote({ ...n, name: now.get(n.name) }) : s;
  });
}
function readRecipes(text) {
  const out = { save: 0, looks: [], mono: [], films: [], kept: [], bad: 0 }; let format = 0, end = -1, last = null, m;
  for (const raw of text.replace(/^\ufeff/, '').split(/[\r\n]+/)) {
    const s = raw.trimEnd();
    if (!s) continue;
    if (s[0] === '#') {
      if ((m = /^# Caduceus recipes (\d+)(?:, save (\d+))?/.exec(s))) { format = Number(m[1]); out.save = Number(m[2] || 0); } else if ((m = /^# End: (\d+)/.exec(s))) end = Number(m[1]); else if (s.startsWith(FILM_TAG)) out.films.push(s); else if (s.startsWith(CAME_TAG) || KEPT.test(s)) out.kept.push(s);
      continue;
    }
    if (s[0] === '+') { if (last) last.mix = s; continue; }
    const [, saved, fav, body] = /^(\d{0,9})(\*?) *(.*)$/.exec(s), file = { saved: Number(saved || 0), fav: !!fav, mix: '', text: body };
    if ((m = /^Caduceus-BW (.{1,12}): [^ ]+$/.exec(body))) { out.mono.push({ name: m[1], ...file }); last = null; continue; }
    const n = readNote(body);
    if (!n || !n.name) { out.bad++; last = null; continue; }
    const f = look(n); last = f.file = file; file.key = line(f); file.name = f.name; out.looks.push(f);
  }
  if (format > FORMAT) throw new Error('This file is from a newer Caduceus than this LookLab. Use the newest LookLab.');
  out.cut = format > 0 && out.looks.length + out.mono.length + out.bad < end || (format > 0 && end < 0);
  return out;
}
// films: the lines of the films that the recipes are made on
function recipesTxt(looks, { save = 0, mono = [], kept = [] } = {}, films = []) {
  if (looks.length > RECIPES_MAX || mono.length > RECIPES_MAX) throw new Error(`The camera holds ${RECIPES_MAX} colour and ${RECIPES_MAX} black and white recipes.`);
  if (!looks.length && !mono.length) throw new Error('There are no recipes to save.');
  const mark = (saved, fav) => (saved || fav ? `${saved || ''}${fav ? '*' : ''} ` : ''), out = [`# Caduceus recipes ${films.length ? FORMAT : 1}, save ${save}`, ...films, ...keptLines(kept, looks)];
  for (const f of looks) {
    const own = f.file, text = line(f), same = own && own.key === text;
    out.push(mark(same ? own.saved : 0, own && own.fav) + (same ? own.text : text));
    if (same && own.mix) out.push(own.mix);                  // a changed recipe is no longer what it was mixed from
  }
  for (const m of mono) out.push(mark(m.saved, m.fav) + m.text);
  out.push(`# End: ${looks.length + mono.length} recipes`);
  return Uint8Array.from(chars(out.join('\r\n') + '\r\n'));
}

// Every recipe in a photo or a text (a Uint8Array), once each. field: a photo, whose comment ends in a mark of OMKit's
function find(b, field) {
  const out = [], seen = new Set(), mark = chars(TAG), max = field ? IN_PHOTO : IN_LINE;
  for (let i = b.indexOf(mark[0]); i >= 0; i = b.indexOf(mark[0], i + 1)) {
    if (!mark.every((c, k) => b[i + k] === c)) continue;
    let s = ''; for (let k = i; k < b.length && s.length < max && b[k] >= 32 && b[k] < 127; k++) s += String.fromCharCode(b[k]);
    const n = readNote(s.trimEnd());
    if (n && !seen.has(s.trimEnd())) { seen.add(s.trimEnd()); out.push(n); }
  }
  return out;
}
const fromPhoto = (buf) => find(new Uint8Array(buf), true)[0] || null;
const fromText = (text) => find(Uint8Array.from(chars(text)), false);
const isPhoto = (buf) => { const b = new Uint8Array(buf); return (b[0] === 0xff && b[1] === 0xd8) || (b[0] === 0x49 && b[1] === 0x49 && b[2] === 0x52); };   // JPEG, ORF
const isOM3Photo = (buf) => { const b = new Uint8Array(buf); let s = ''; for (let i = 0; i < Math.min(b.length, 131072); i++) s += String.fromCharCode(b[i]); return /om3\.[12]\.[A-Za-z0-9_-]{43}/.test(s); };

// OMKit's own film presets by the number a recipe names its film with: the CRC-32 of the file's name
// without .ISP (film.c)
const FILMS = Object.fromEntries((
  'AEROCLR=Aerocolor;C200=Fuji C200;CPLUS2SC=ColorPlus;E100DAY=E100 Day;E100NIGHT=E100 Night;EKTAR=Ektar 100;ETERNA=Eterna 500;' +
  'GOLD=Gold 200;HP5SC=HP5 Plus;KCHR50S=K64 Expired;KCHRW=K64 Warm;KDK5222HC=Double-X;NATURA=Natura 1600;OLDORTHO=Old Ortho;' +
  'OLDORTHOT=Ortho Toned;OLDORTHOUXP=Ortho Under;PORTRA160=Portra 160;PORTRA400=Portra 400;PORTRA800=Portra 800;PRO400H=Pro 400H;PSYSOLAR=Solarised;' +
  'SFX200=SFX 200;SUPERIA=Superia 200;TRIX=Tri-X 400;TRIXHC=Tri-X HC;TRIXSHC=Tri-X SHC;ULTRAMAX=UltraMax 400;VIS3200T=Vision3 200T;' +
  'VIS3250D=Vision3 250D;XTRA400=X-Tra 400;XTRA400EXP=X-Tra Exp;XTRA400SCAN=X-Tra Scan').split(';').map((s) => s.split('=')).map(([file, name]) => [crc32(chars(file)), name]));

root.PhotoCode = { empty, copy, sealed, unsealed, readNote, writeNote, look, note, line, readRecipes, recipesTxt, RECIPES_MAX, fromPhoto, fromText, isPhoto, isOM3Photo, FILMS };
if (typeof module !== 'undefined') module.exports = root.PhotoCode;
})(typeof globalThis !== 'undefined' ? globalThis : this);
