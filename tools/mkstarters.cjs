#!/usr/bin/env node
// The card's IMPORT.TXT as a header for the host tests (tests/bank_test.cjs checks that it is the same):
//   node tools/mkstarters.cjs > omkit3/modules/cadcolor/tests/starters_file.h
// To change the starters themselves, open omkit3/modules/cadcolor/IMPORT.TXT in LookLab, save over it, then run this.
'use strict';
const fs = require('fs'), path = require('path');
const text = fs.readFileSync(path.join(__dirname, '../omkit3/modules/cadcolor/IMPORT.TXT'), 'latin1').replace(/\r\n/g, '\n');
process.stdout.write(`/* ../IMPORT.TXT, made by tools/mkstarters.cjs */\n#define LOADED_TXT \\\n${text.split('\n').slice(0, -1).map((l) => `    ${JSON.stringify(l + '\r\n').replace(/\?/g, '\\?')}`).join(' \\\n')}\n`);
