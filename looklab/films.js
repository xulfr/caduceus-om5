// The films a recipe can be made on, wherever they came from: OMKit's presets (presets.js), LUTs and .ISP files made into films
// here, and those that came with a recipe file. And a recipe on one of them as the editor works on it: each of the film's four
// parts stays the film's own until a slider of it is moved (sliders.js). A recipe is a look of LookLab's (photocode.js look).
'use strict';
(function (root) {
const node = typeof module !== 'undefined', K = node ? require('./filmpack.js') : FilmPack, S = node ? require('./sliders.js') : Sliders, T = node ? require('./tables.js') : Tables, I = node ? require('./isp.js') : ISP;
const CODE = node ? require('./photocode.js') : PhotoCode, LIST = node ? require('./presets.js') : PRESETS, { P } = T;
const CARRY = 24, POOL = 28672;                            // film.h: how many the camera takes, and their bytes
const number = (stem) => I.crc32(Uint8Array.from(stem, (c) => c.charCodeAt(0))) || 1;      // film.c: a film in OMKIT/FILMLOOK, by its file's name
const KIND = { 'Aerocolor': 'neg', 'Eterna 500': 'print', 'Vision3 200T': 'print', 'Vision3 250D': 'print', 'E100 Day': 'slide', 'E100 Night': 'slide', 'K64 Expired': 'slide', 'K64 Warm': 'slide', 'Solarised': 'other' };

const films = new Map();                                   // by number; OMKit's are unpacked when first asked for
for (const entry of LIST) {
  const at = entry.indexOf(' '), stem = entry.slice(0, at), text = entry.slice(at + 1), id = number(stem), name = CODE.FILMS[id]; let whole = null;
  films.set(id, { id, name, preset: true, get group() { return this.mono ? 'bw' : KIND[name] || 'neg'; }, get mono() { return this.film().mono; }, film() { return whole = whole || { ...K.readLine(text), id }; } });
}
/** The film with this number: { id, name, block, sliders, mono, rgb } or null */
const get = (id) => { const f = id && films.get(id); return f ? f.film() : null; };
const presets = () => [...films.values()].filter((f) => f.preset), carried = () => [...films.values()].filter((f) => !f.preset).map((f) => f.film());
/** A film with its tables in hand, from now on one of them: its number */
function add({ name, block, sliders, mono, rgb = 0x808080, line }) {
  const id = K.idOf(block), film = { id, name, block, sliders, mono: !!mono, rgb }; film.line = line || K.line(film);
  films.set(id, { id, name, preset: false, film: () => film }); return id;
}
/** A line of a recipe file or of a code: the film's number, 0 - damaged */
function addLine(line) { const f = K.readLine(line.trim()); if (!f) return 0; if (!films.has(f.id)) add({ ...f, line: line.trim() }); return f.id; }
/** Why the camera would refuse these tables, '' - it takes them (OMKit's ispdrv.c, block_bad): then the photo has no look at all */
function refused(block) {
  const v = new DataView(block.buffer, block.byteOffset, block.byteLength), at = (a) => v.getUint16(a, true); if (block.length !== T.STOCK.length || at(0) !== 1 || (at(2) & 31) !== 31) return 'it has not all of the five tables that recipes work on';
  for (let k = 0; k < 3; k++) { const sum = [0, 2, 4].reduce((s, a) => s + v.getInt16(8 + 6 * k + a, true), 0); if (sum < 32 || sum > 512) return 'its colour mix is out of range'; }
  for (let k = 0; k < 12; k++) if (at(2080) >> k & 1 && [32768, 32768, 1023, 1023, 1023, 1023].some((most, i) => at(2088 + 24 * k + 2 * i) > most)) return 'its colour ranges are out of range';
  for (let a = 2376; a < block.length; a += 2) if (at(a) >= 16384 && at(a) < 49152) return 'its weights are out of range';
  return '';
}
/** A film's tables alone: with its slider values worked out, and whether it is black and white */
function fromBlock(name, block) {
  const v = new DataView(block.buffer, block.byteOffset, block.byteLength), why = refused(block); if (why) throw new Error(`The camera would not take this film: ${why}.`);
  const mono = !v.getUint16(28, true) && !v.getUint16(30, true); return add({ name, block, mono, rgb: band(block), sliders: S.fit(block, { mono }).sliders });
}
/** The colour a film is shown with: what it makes of a warm mid tone */
const band = (block) => I.rgb(I.readBlock(block), I.light([0.55, 0.27, 0.13]), [0, 0, 0]).reduce((n, v) => n * 256 + Math.round(255 * v), 0);

/** The film lines that go with these recipes; came: the numbers of those the opened file had. Studio's custom modes and mixes can
 *  need a film that no recipe in the list has, so those stay, the newest first, for as long as there is room */
function lines(looks, came = []) {
  const used = [...new Set(looks.map(idOf).filter((id) => films.has(id) && !films.get(id).preset))], out = []; let bytes = 0;
  for (const id of [...new Set([...used, ...[...came].reverse()])]) {
    const f = get(id); if (!f || !f.line) continue;
    const n = CODE.unsealed(f.line.slice(K.TAG.length), K.MOST + 2).bytes.length;
    if (out.length >= CARRY || bytes + n > POOL) { if (used.includes(id)) throw new Error(`The camera has room for about ${out.length} films of your own, and these recipes use ${used.length}. Remove a few recipes first.`); continue; }
    bytes += n; out.push(f.line);
  }
  return out;
}

// ---------------------------------------------------------------- a recipe on a film
const noteOf = (f) => f.from && f.from.om5, idOf = (f) => (noteOf(f) ? noteOf(f).film : 0), filmOf = (f) => get(idOf(f));
/** A recipe on a film, nothing set over it: daylight stock, as Studio shoots with the film itself */
function recipe(id, name = get(id).name) { const n = CODE.empty(); n.name = name; n.film = id; n.wb = [2, 0]; return CODE.look(n); }
// f takes over n, as it is the same recipe still; start: what "Reset" goes back to, null - the library's
function become(f, n) { const { name, file, from = {}, start } = f, was = start !== undefined ? start : from.om5 ? CODE.copy(from.om5) : null; Object.assign(f, CODE.look(n), { name, from: { ...from, om5: n } }, file ? { file } : {}, { start: was }); }
/** The recipe as its sliders show it: what the film does is in them */
const shown = (f) => S.shown(CODE.note(f), filmOf(f));
/** Something of `part` (tables.js P; 0: of no part) is to change: from now on the part is the sliders', set to what the film does */
function open(f, part) { const film = filmOf(f), n = CODE.note(f); if (!film || !part || !S.open(n, film, part)) return false; become(f, n); return true; }
/** set(note) on the recipe's whole note, after the part is open */
function edit(f, part, set) { const n = CODE.note(f), film = filmOf(f); if (film && part) S.open(n, film, part); set(n); become(f, n); }
function close(f, part) { const n = CODE.note(f), film = filmOf(f); if (film && film.mono && part & (P.COLOUR | P.SAT)) part |= P.COLOUR | P.SAT; S.close(n, part); become(f, n); }
/** For a camera without films: as sliders, where all of the film can be. A black and white one stays named: its greys need more than that */
function flat(f) { const film = filmOf(f), n = film && shown(f); if (!film || film.mono || n.parts[0] !== P.ALL) return f; const o = CODE.copy(f); n.film = 0; n.parts = [0]; become(o, n); return o; }

const api = { get, presets, carried, add, addLine, refused, fromBlock, band, number, lines, idOf, filmOf, recipe, shown, open, edit, close, flat, CARRY };
if (node) module.exports = api; else root.Films = api;
})(typeof window !== 'undefined' ? window : globalThis);
