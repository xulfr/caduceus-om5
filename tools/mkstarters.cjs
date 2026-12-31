#!/usr/bin/env node
// Studio's ten starters as lines of RECIPES.TXT, for omkit3/modules/cadcolor/starters.h:
//   node tools/mkstarters.cjs > omkit3/modules/cadcolor/starters.h
// The source is the look file of v0.4.0-dev3 (OM5F, 80 bytes a look: 12 hues, 12 lightnesses, 12 saturations, the WB shift
// on, A-B, G-M, the WB mode + 1 and Kelvin step, contrast, sharpness, shading, shadows, midtones, highlights; the name at 64).
'use strict';
const fs = require('fs'), path = require('path');
const { line } = require('../looklab/photocode.js'), { KELVINS } = require('../looklab/bank.js'), { libName } = require('../looklab/app.js');
const b = fs.readFileSync(path.join(__dirname, '../releases/v0.4.0-dev3/LOOKS.BIN')), WB = ['camera', 'auto', 'daylight', 'shade', 'cloudy', 'kelvin'];
for (let i = 0; i < b.readUInt16LE(14); i++) {
  const at = 32 + 80 * i, g = (k) => b.readInt8(at + k), list = (k) => Array.from({ length: 12 }, (_, j) => g(k + j));
  const f = { name: libName({ name: b.toString('latin1', at + 64, at + 76).replace(/\0.*/, '') }), hue: list(0), light: list(12), sat: list(24), wb: g(36) ? [g(37), g(38)] : null,
    wb_mode: g(39) ? WB[g(39) - 1] : 'daylight', kelvin: KELVINS[g(40) + 35], contrast: g(41), sharpness: g(42), shading: g(43), shadows: g(44), midtones: g(45), highlights: g(46) };
  process.stdout.write(`    ${JSON.stringify(line(f))},\n`);
}
