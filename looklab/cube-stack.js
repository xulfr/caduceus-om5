/* Browser-local 3D .cube parsing and sequential composition. */
'use strict';

const CubeStack = (() => {
  const MAX_LAYERS = 8;
  const MAX_CUBE_BYTES = 12 * 1024 * 1024;
  const MAX_PROJECT_BYTES = 32 * 1024 * 1024;
  const NUMBER = /^[+-]?(?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?$/i;

  function parseCube(source) {
    let title = '', size = 0, table, count = 0;
    const domain = { DOMAIN_MIN: [0, 0, 0], DOMAIN_MAX: [1, 1, 1] };
    const seen = new Set();
    for (const [index, raw] of source.split(/\r?\n/).entries()) {
      const line = raw.trim().replace(/"(?:[^"\\]|\\.)*"|#.*$/g, (part) => part[0] === '#' ? '' : part).trim();
      if (!line) continue;
      const fail = (message) => { throw new Error(`Line ${index + 1}: ${message}`); };
      const [kind, ...args] = line.split(/\s+/);
      if (kind === 'LUT_1D_SIZE' || kind === 'LUT_1D_INPUT_RANGE') fail('This tool supports standalone 3D cubes.');
      if (['TITLE', 'LUT_3D_SIZE', 'DOMAIN_MIN', 'DOMAIN_MAX', 'LUT_3D_INPUT_RANGE'].includes(kind)) {
        if (count || seen.has(kind)) fail('Repeated or misplaced header.');
        seen.add(kind);
        const valid = (n) => args.length === n && args.every((x) => NUMBER.test(x) && Number.isFinite(Number(x)));
        if (kind === 'TITLE') {
          const match = /^TITLE\s+"(.*)"$/.exec(line);
          if (!match) fail('Expected a quoted title.');
          title = match[1];
        } else if (kind === 'LUT_3D_SIZE') {
          if (!valid(1) || !/^\d+$/.test(args[0]) || Number(args[0]) < 2 || Number(args[0]) > 65) {
            fail('Supported 3D table sizes are 2 through 65.');
          }
          size = Number(args[0]);
          table = new Float32Array(size ** 3 * 3);
        } else if (kind === 'LUT_3D_INPUT_RANGE') {
          if (seen.has('DOMAIN_MIN') || seen.has('DOMAIN_MAX') || !valid(2)) fail('Expected a single valid input range.');
          domain.DOMAIN_MIN.fill(Number(args[0]));
          domain.DOMAIN_MAX.fill(Number(args[1]));
        } else {
          if (seen.has('LUT_3D_INPUT_RANGE') || !valid(3)) fail('Expected three valid domain values.');
          domain[kind] = args.map(Number);
        }
        continue;
      }
      const values = [kind, ...args];
      if (!table || count >= table.length || values.length !== 3 ||
          values.some((v) => !NUMBER.test(v) || !Number.isFinite(Math.fround(Number(v))))) {
        fail('Expected a finite RGB row in the declared 3D table.');
      }
      for (const value of values) table[count++] = Number(value);
    }
    if (!table || count !== table.length) throw new Error('The file does not contain the declared number of RGB rows.');
    const min = domain.DOMAIN_MIN;
    const span = domain.DOMAIN_MAX.map((max, channel) => max - min[channel]);
    if (span.some((width) => !Number.isFinite(width) || width <= 0)) throw new Error('Each domain maximum must exceed its minimum.');
    return { title, size, table, min, span };
  }

  function sample(cube, rgb, out = [0, 0, 0], positions = [0, 0, 0]) {
    const { size, table, min, span } = cube;
    for (let c = 0; c < 3; c++) positions[c] = Math.max(0, Math.min(1, (rgb[c] - min[c]) / span[c])) * (size - 1);
    const x = Math.min(size - 2, Math.floor(positions[0]));
    const y = Math.min(size - 2, Math.floor(positions[1]));
    const z = Math.min(size - 2, Math.floor(positions[2]));
    const dx = positions[0] - x, dy = positions[1] - y, dz = positions[2] - z;
    const row = 3 * size, plane = row * size, at = z * plane + y * row + x * 3;
    const mix = (a, b, t) => a + (b - a) * t;
    for (let c = 0; c < 3; c++) {
      const i = at + c;
      const low = mix(mix(table[i], table[i + 3], dx), mix(table[i + row], table[i + row + 3], dx), dy);
      const high = mix(mix(table[i + plane], table[i + plane + 3], dx),
        mix(table[i + plane + row], table[i + plane + row + 3], dx), dy);
      out[c] = mix(low, high, dz);
    }
    return out;
  }

  function applyStack(source, destination, layers) {
    const active = layers.filter(({ amount }) => amount !== 0);
    const rgb = [0, 0, 0], mapped = [0, 0, 0], positions = [0, 0, 0];
    for (let i = 0; i < source.length; i += 4) {
      for (let c = 0; c < 3; c++) rgb[c] = source[i + c] / 255;
      for (const { cube, amount } of active) {
        sample(cube, rgb, mapped, positions);
        for (let c = 0; c < 3; c++) rgb[c] += (mapped[c] - rgb[c]) * amount / 100;
      }
      for (let c = 0; c < 3; c++) destination[i + c] = rgb[c] * 255;
      destination[i + 3] = source[i + 3];
    }
  }

  const encoder = new TextEncoder();

  function readLayer(name, source, amount = 100) {
    if (typeof name !== 'string' || !name.trim() || name.length > 255 ||
        typeof source !== 'string' || encoder.encode(source).length > MAX_CUBE_BYTES) {
      throw new Error('A cube needs a filename and must be at most 12 MiB.');
    }
    if (!Number.isInteger(amount) || amount < 0 || amount > 100) throw new Error('Layer strength must be 0–100%.');
    return { name, source, amount, cube: parseCube(source) };
  }

  function writeProject(layers) {
    const text = JSON.stringify({ format: 'caduceus-looklab-stack', version: 1, reference: 'sRGB',
      layers: layers.map(({ name, source, amount }) => ({ name, source, amount })) });
    if (encoder.encode(text).length > MAX_PROJECT_BYTES) throw new Error('The project exceeds 32 MiB.');
    return text;
  }

  function readProject(text) {
    if (encoder.encode(text).length > MAX_PROJECT_BYTES) throw new Error('The project exceeds 32 MiB.');
    const project = JSON.parse(text);
    if (project?.format !== 'caduceus-looklab-stack' || project.version !== 1 || project.reference !== 'sRGB' ||
        !Array.isArray(project.layers) || project.layers.length > MAX_LAYERS) {
      throw new Error('Unsupported LookLab cube project.');
    }
    return project.layers.map((layer) => {
      if (!layer || !Object.hasOwn(layer, 'amount')) throw new Error('A layer is missing its strength.');
      return readLayer(layer.name, layer.source, layer.amount);
    });
  }

  return { parseCube, sample, applyStack, readLayer, writeProject, readProject, MAX_LAYERS, MAX_CUBE_BYTES, MAX_PROJECT_BYTES };
})();

if (typeof module !== 'undefined') module.exports = CubeStack;
