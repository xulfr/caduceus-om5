/* Fit only the pointwise controls in the current OM5F v1 format. */
'use strict';

const FitRecipe = (() => {
  function colourGrid(size, inset) {
    const data = new Uint8ClampedArray(size ** 3 * 4);
    let offset = 0;
    for (let b = 0; b < size; b++) for (let g = 0; g < size; g++) for (let r = 0; r < size; r++) {
      for (const value of [r, g, b]) data[offset++] = Math.round(255 * (value + inset) / (size - 1 + 2 * inset));
      data[offset++] = 255;
    }
    return { data, width: size ** 3, height: 1 };
  }

  function measure(a, b) {
    const errors = [];
    let sum = 0;
    for (let i = 0; i < a.length; i += 4) for (let c = 0; c < 3; c++) {
      const error = Math.abs(a[i + c] - b[i + c]);
      sum += error;
      errors.push(error);
    }
    errors.sort((x, y) => x - y);
    return { mean: sum / errors.length, p95: errors[Math.ceil(errors.length * 0.95) - 1] };
  }

  function fit({ layers, render, blank, applyStack }) {
    const train = colourGrid(7, 0), verify = colourGrid(11, 0.5);
    const target = new Uint8ClampedArray(train.data.length);
    const check = new Uint8ClampedArray(verify.data.length);
    const out = { data: new Uint8ClampedArray(train.data.length) };
    const validation = { data: new Uint8ClampedArray(verify.data.length) };
    applyStack(train.data, target, layers);
    applyStack(verify.data, check, layers);

    const recipe = blank();
    const identity = train.data.every((value, i) => value === target[i]) &&
      verify.data.every((value, i) => value === check[i]);
    render(verify, validation, recipe);
    const baseline = measure(validation.data, check);
    if (identity) return { recipe, baseline, error: baseline };

    recipe.wb = [0, 0];
    const fields = ['shadows', 'midtones', 'highlights', 'contrast']
      .map((key) => ({ values: recipe, key, limit: key === 'contrast' ? 2 : 7 }));
    for (const [key, limit] of [['hue', 7], ['sat', 5], ['light', 7], ['wb', 7]]) {
      for (let i = 0; i < recipe[key].length; i++) fields.push({ values: recipe[key], key: i, limit });
    }

    function score() {
      render(train, out, recipe);
      let error = 0;
      for (let i = 0; i < target.length; i += 4) for (let c = 0; c < 3; c++) {
        const delta = target[i + c] - out.data[i + c];
        error += delta * delta;
      }
      return error;
    }

    let best = score();
    for (const step of [3, 2, 1, 1]) {
      for (const { values, key, limit } of fields) {
        const original = values[key];
        let chosen = original;
        for (const direction of [-1, 1]) {
          const candidate = original + step * direction;
          if (Math.abs(candidate) > limit) continue;
          values[key] = candidate;
          const error = score();
          if (error < best) { best = error; chosen = candidate; }
        }
        values[key] = chosen;
      }
    }
    if (recipe.wb.every((value) => value === 0)) recipe.wb = null;
    render(verify, validation, recipe);
    const error = measure(validation.data, check);
    return error.mean < baseline.mean
      ? { recipe, baseline, error }
      : { recipe: blank(), baseline, error: baseline };
  }

  return { fit };
})();

if (typeof module !== 'undefined') module.exports = FitRecipe;
