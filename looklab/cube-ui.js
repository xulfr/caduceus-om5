'use strict';

// Shares LookLab's photo, recipe bank and download controls.
(() => {
  let layers = [];
  let result = null;
  let worker = null;
  let previewCache = null;
  const picker = $('cube-files');
  const modes = $('cube-view');
  const splitControl = $('cube-split');

  const status = (text, error = false) => {
    $('cube-status').textContent = text;
    $('cube-status').classList.toggle('bad', error);
  };

  function refreshActions() {
    $('cube-fit').disabled = !layers.length || !!worker;
    $('cube-project-save').disabled = !layers.length;
    $('cube-stack-view').disabled = !layers.length;
    $('cube-fitted-view').disabled = !result;
    $('cube-compare-view').disabled = !result;
    if (!result && ['fit', 'compare'].includes(modes.value)) modes.value = 'stack';
    $('cube-compare-labels').hidden = modes.value !== 'compare';
    $('cube-use-fit').hidden = !result;
  }

  function drawLayers() {
    const list = $('cube-layers');
    list.replaceChildren();
    layers.forEach((layer, i) => {
      const percentage = el('output', {}, `${layer.amount}%`);
      const strength = el('input', {
        type: 'range', min: 0, max: 100, step: 1, value: layer.amount,
        'aria-label': `Strength for layer ${i + 1}`,
        oninput: () => {
          layer.amount = Number(strength.value);
          percentage.textContent = `${layer.amount}%`;
          stackChanged(false);
        },
      });
      const move = (delta) => {
        const target = i + delta;
        [layers[i], layers[target]] = [layers[target], layers[i]];
        stackChanged();
        list.children[target].querySelector('input').focus();
      };
      const button = (delta, text, disabled) => el('button', {
        type: 'button', 'aria-label': `Move layer ${i + 1} ${delta < 0 ? 'up' : 'down'}`,
        disabled: disabled ? '' : null, onclick: () => move(delta),
      }, text);
      const remove = el('button', {
        type: 'button', 'aria-label': `Remove layer ${i + 1}`,
        onclick: () => {
          layers.splice(i, 1);
          stackChanged();
          (list.children[Math.min(i, layers.length - 1)]?.querySelector('input') ?? picker).focus();
        },
      }, 'Remove');
      list.append(el('li', {},
        el('div', { class: 'cube-layer-title' },
          el('span', { class: 'cube-order' }, String(i + 1)),
          el('strong', { title: layer.name }, layer.name),
          el('div', { class: 'tools' }, button(-1, '↑', i === 0), button(1, '↓', i === layers.length - 1), remove)),
        el('label', { class: 'cube-strength' }, el('span', {}, 'Strength'), strength, percentage)));
    });
  }

  function stackChanged(redraw = true) {
    worker?.terminate();
    worker = null;
    result = null;
    previewCache = null;
    modes.value = layers.length ? 'stack' : 'recipe';
    if (redraw) drawLayers();
    refreshActions();
    status('');
    drawPreview();
  }

  picker.addEventListener('change', async () => {
    const files = Array.from(picker.files);
    picker.value = '';
    if (!files.length) return;
    try {
      if (layers.length + files.length > CubeStack.MAX_LAYERS) throw new Error('A stack can hold up to eight cubes.');
      const added = [];
      for (const file of files) {
        if (file.size > CubeStack.MAX_CUBE_BYTES) throw new Error(`${file.name} exceeds 12 MiB.`);
        try { added.push(CubeStack.readLayer(file.name, await file.text())); }
        catch (error) { throw new Error(`${file.name}: ${error.message}`); }
      }
      // Other asynchronous imports may have completed while waiting for the file.
      if (layers.length + added.length > CubeStack.MAX_LAYERS) throw new Error('A stack can hold up to eight cubes.');
      CubeStack.writeProject([...layers, ...added]);
      layers.push(...added);
      stackChanged();
    } catch (error) {
      status(error.message, true);
    }
  });

  $('cube-project-save').addEventListener('click', () => {
    try {
      download(CubeStack.writeProject(layers), 'looklab-stack.json');
      status('Stack project downloaded.');
    } catch (error) {
      status(error.message, true);
    }
  });

  $('cube-project-open').addEventListener('change', async (event) => {
    const file = event.target.files[0];
    event.target.value = '';
    if (!file) return;
    try {
      if (file.size > CubeStack.MAX_PROJECT_BYTES) throw new Error('The project exceeds 32 MiB.');
      layers = CubeStack.readProject(await file.text());
      stackChanged();
      status(`Opened ${file.name}.`);
    } catch (error) {
      status(error.message, true);
    }
  });

  $('cube-fit').addEventListener('click', () => {
    const failed = (message) => {
      worker?.terminate();
      worker = null;
      refreshActions();
      status(message, true);
    };
    try {
      const activeWorker = new Worker('fit-worker.js');
      worker = activeWorker;
      activeWorker.onmessage = ({ data }) => {
        if (worker !== activeWorker) return;
        if (data.errorMessage) { failed(data.errorMessage); return; }
        activeWorker.terminate();
        worker = null;
        result = data;
        if (previewCache) previewCache.fit = null;
        modes.value = 'compare';
        refreshActions();
        const residual = data.error.mean.toFixed(1);
        const baseline = data.baseline.mean.toFixed(1);
        status(`Model error ${residual} of 255 per channel (before fitting ${baseline}). 95% of channel errors are at most ${data.error.p95}. Compare the previews before exporting.`);
        drawPreview();
      };
      activeWorker.onerror = () => {
        if (worker === activeWorker) failed('The fitter could not start. Open LookLab from a web server.');
      };
      activeWorker.postMessage(layers.map(({ amount, cube }) => ({ amount, cube })));
      refreshActions();
      status('Fitting camera settings…');
    } catch (error) {
      failed(error.message);
    }
  });

  function useFit(replace) {
    if (!result) return;
    if (!replace && films.length >= MAX_FILMS) {
      status('Your export bank is full. Remove a look or replace the selected look.', true);
      return;
    }
    const name = $('cube-look-name').value.trim();
    const error = nameProblem(name);
    if (error) {
      status(error, true);
      $('cube-look-name').focus();
      return;
    }
    const recipe = { ...clone(result.recipe), name };
    if (replace) films[sel] = recipe;
    else { films.push(recipe); sel = films.length - 1; }
    modes.value = 'recipe';
    refreshActions();
    drawAll();
    status(`${name} is in your look bank. Save LOOKS.BIN to export it.`);
  }
  $('cube-add-fit').addEventListener('click', () => useFit(false));
  $('cube-replace-fit').addEventListener('click', () => useFit(true));
  modes.addEventListener('change', () => {
    refreshActions();
    drawPreview();
  });

  splitControl.addEventListener('input', drawPreview);

  previewOverride = (input, output) => {
    const mode = modes.value;
    if (mode === 'recipe' || !layers.length) return false;

    if (previewCache?.input !== input) previewCache = { input, stack: null, fit: null };
    if (mode !== 'fit' && !previewCache.stack) {
      previewCache.stack = new Uint8ClampedArray(input.data.length);
      CubeStack.applyStack(input.data, previewCache.stack, layers);
    }
    if (mode !== 'stack' && !previewCache.fit) {
      previewCache.fit = new Uint8ClampedArray(input.data.length);
      render(input, { data: previewCache.fit }, result.recipe);
    }

    if (mode === 'compare') {
      output.data.set(previewCache.fit);
      const split = Math.floor(input.width * Number(splitControl.value) / 100) * 4;
      const row = input.width * 4;
      for (let offset = 0; offset < input.data.length; offset += row) {
        output.data.set(previewCache.stack.subarray(offset, offset + split), offset);
      }
    } else {
      output.data.set(previewCache[mode]);
    }
    return true;
  };
  refreshActions();
})();
