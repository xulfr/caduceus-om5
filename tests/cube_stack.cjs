'use strict';

const assert = require('node:assert/strict');
const { test } = require('node:test');
const { sample, readLayer, parseCube, applyStack, readProject, writeProject } = require('../looklab/cube-stack');
const { fit } = require('../looklab/fit-recipe');
const { render, blank, looksBin, readLooks } = require('../looklab/app');

function makeCube(map, domain = '') {
  const rows = [];
  for (let b = 0; b < 2; b++) for (let g = 0; g < 2; g++) for (let r = 0; r < 2; r++) rows.push(map(r, g, b).join(' '));
  return `# test fixture\nTITLE "Test #cube" # a comment\nLUT_3D_SIZE 2\n${domain}\n${rows.join('\n')}\n`;
}

const identity = makeCube((r, g, b) => [r, g, b]);

function pixel(layers, rgba) {
  const out = new Uint8ClampedArray(4);
  applyStack(Uint8ClampedArray.from(rgba), out, layers);
  return Array.from(out);
}

test('3D sampling uses red-fastest order and normalises per-channel domain', () => {
  const cube = parseCube(makeCube((r, g, b) => [b, r, g], 'DOMAIN_MIN 0 0 0\nDOMAIN_MAX 2 4 8'));
  assert.equal(cube.title, 'Test #cube');
  assert.deepEqual(sample(cube, [0.5, 2, 6]), [0.75, 0.25, 0.5]);
  assert.deepEqual(sample(cube, [-1, 9, 8]), [1, 0, 1]);
  assert.deepEqual(sample(parseCube(makeCube((r, g, b) => [r, g, b], 'LUT_3D_INPUT_RANGE -1 1')),
    [-1, 0, 1]), [0, 0.5, 1]);
});

test('invalid, ambiguous, and 1D tables fail clearly', () => {
  assert.throws(() => parseCube(identity.replace('LUT_3D_SIZE 2', 'LUT_1D_SIZE 2')), /standalone 3D/);
  assert.throws(() => parseCube(identity.replace('LUT_3D_SIZE 2', 'LUT_3D_SIZE 66')), /2 through 65/);
  assert.throws(() => parseCube(identity.replace('LUT_3D_SIZE 2', 'LUT_3D_SIZE 2\nLUT_3D_SIZE 2')), /Repeated/);
  assert.throws(() => parseCube(identity.replace('0 0 0', 'NaN 0 0')), /finite RGB/);
  assert.throws(() => parseCube(identity + '0 0 0'), /declared 3D table/);
  assert.throws(() => parseCube(identity.replace('1 1 1', '')), /declared number/);
  assert.throws(() => parseCube(identity.replace('LUT_3D_SIZE 2', 'LUT_3D_SIZE 2\nDOMAIN_MIN 1 0 0')), /exceed/);
});

test('layer strength has exact endpoints, alpha is preserved, and order matters', () => {
  const invert = readLayer('Invert.cube', makeCube((r, g, b) => [1 - r, 1 - g, 1 - b]), 100);
  const darken = readLayer('Darken.cube', makeCube((r, g, b) => [r / 2, g / 2, b / 2]), 50);
  const rgba = [64, 128, 200, 93];
  assert.deepEqual(pixel([{ ...invert, amount: 0 }], rgba), rgba);
  assert.deepEqual(pixel([invert], rgba), [191, 127, 55, 93]);
  assert.deepEqual(pixel([invert, darken], rgba), [143, 95, 41, 93]);
  assert.deepEqual(pixel([darken, invert], rgba), [207, 159, 105, 93]);
});

test('project saves original source and rejects bad strength without reparsing as defaults', () => {
  const layers = [readLayer('A.cube', identity, 70), readLayer('B.cube', identity, 25)];
  const saved = writeProject(layers);
  assert.deepEqual(readProject(saved), layers);
  assert.throws(() => readProject(saved.replace('"amount":70', '"amount":101')), /0–100%/);
  assert.throws(() => readProject(saved.replace(',"amount":70', '')), /missing its strength/);
  assert.throws(() => readProject(saved.replace('"version":1', '"version":2')), /Unsupported/);
});

test('identity and zero-strength stacks fit a neutral recipe', () => {
  for (const layer of [readLayer('Identity.cube', identity), readLayer('Ignored.cube',
    makeCube((r, g, b) => [b, g, r]), 0)]) {
    const out = fit({ layers: [layer], render, blank, applyStack });
    assert.deepEqual(out.recipe, blank());
  }
});

test('a fitted cast improves held-out model error and exports as OM5F v1', () => {
  const layer = readLayer('Warm.cube', makeCube((r, g, b) => [r, g * 0.97, b * 0.86]), 70);
  const { recipe, baseline, error } = fit({ layers: [layer], render, blank, applyStack });
  assert.ok(error.mean < baseline.mean * 0.8, `fit: ${error.mean}; neutral: ${baseline.mean}`);
  assert.deepEqual(readLooks(looksBin([{ ...recipe, name: 'Warm' }])), [{ ...recipe, name: 'Warm' }]);
});
