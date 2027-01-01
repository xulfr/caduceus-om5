// LookLab's LUT view: .cube files and recipes, one over the other, into one new recipe that carries its film. Shares the picture and the recipe list with app.js
'use strict';
const LutView = (() => {
  const PARTS = ['isp.js', 'prior.js', 'fit.js', 'bank.js', 'photocode.js', 'tables.js', 'sliders.js'], SETTINGS = [['contrast', 'Contrast'], ['highlights', 'Highlights'], ['shadows', 'Shadows'], ['saturation', 'Saturation']];
  let layers = [], base = 'picture', settings = { ...LUT.PLAIN }, extra = null, posted = null, view = 'split', split = 0.5, wanted = null, camera = null, block = null, sliders = null, worker = null, wait = 0, named = false, photos = null, mono = '';

  const tell = (text, bad) => { $('lutmsg').textContent = text; $('lutmsg').className = bad ? 'msg bad' : 'msg'; };
  const look = () => ({ base, settings, layers });
  const plain = (s) => s.toLowerCase().replace(/[^a-z0-9]/g, '');
  const stem = (name) => name.trim().replace(/\s+/g, '-').replace(/[^A-Za-z0-9_-]/g, '');
  const problem = (name) => nameProblem(name) || (!stem(name) ? 'The name needs a letter or a digit.' : PhotoCode.FILMS[Films.number(stem(name).toUpperCase())] ? 'One of OM Kit\'s own films has this name. Choose another, or it would be replaced on your card.' : null);

  // ---------------------------------------------------------------- the LUTs
  async function take(files) {
    const cubes = [...files].filter((f) => /\.cube$/i.test(f.name));
    if (!cubes.length) { tell('Choose a LUT in the .cube format.', true); return; }
    try {
      const got = [];
      for (const f of cubes) {
        if (f.size > LUT.BYTES) throw new Error(`${f.name} is too large.`);
        try { const lut = LUT.parse(await f.text()); got.push({ name: f.name.replace(/\.cube$/i, '').replace(/[_+]+/g, ' '), lut, amount: 100 }); } catch (e) { throw new Error(`${f.name}: ${e.message}`); }
      }
      put(got);
      if (posted) arrange();
      if (layers[0].lut.base) base = layers[0].lut.base;
      if (!named) $('lutname').value = (layers[0].name.replace(/\bby\b.*$/i, '').trim() || layers[0].name).slice(0, NAME_MAX).trim();
      changed(true);
    } catch (e) { tell(e.message, true); }
  }
  function put(got) {
    if (layers.length + got.length > LUT.LAYERS) throw new Error(`Up to ${LUT.LAYERS} can go over each other. Remove one first.`);
    layers.push(...got); tell('');
  }
  // One of the recipes in the list as a layer: what it does to a finished picture, with its white balance shift
  function takeRecipe(f) {
    try {
      const film = Films.filmOf(f), lut = Preview.asLut(Preview.change(PhotoCode.note(f), film && film.block), f.wb); put([{ name: f.name, lut: { ...lut, title: f.name, base: 'picture' }, amount: 100 }]);
      if (layers.length === 1) base = 'picture'; if (!named) $('lutname').value = `${(/^.{1,8}(?=$| )/.exec(f.name) || [f.name.slice(0, NAME_MAX - 4)])[0].trim()} mix`; changed(true);
    } catch (e) { tell(e.message, true); }
  }
  // The LUTs in the order and at the strength a posted recipe says
  function arrange() {
    const left = [...layers], out = [], missing = [];
    posted.names.forEach((name, k) => {
      if (!name) return;
      const at = left.findIndex((l) => plain(l.name).startsWith(plain(name)) || plain(l.lut.title).startsWith(plain(name)));
      if (at < 0) missing.push(name); else { const [l] = left.splice(at, 1); l.amount = posted.amounts[k]; out.push(l); }
    });
    if (out.length) { left.forEach((l) => { l.amount = 0; }); layers = [...out, ...left]; }
    tell(missing.length ? `The recipe also needs the LUT ${missing.join(' and ')}. Add its .cube file.` : out.length ? 'The LUTs are set as the recipe says.' : '', !!missing.length);
  }
  function usePosted() {
    const got = LUT.recipe($('luttext').value);
    if (!got) { tell('No settings were found in this text. It should have lines like "Contrast: -1" and "LUT 1 Opacity: 40%".', true); return; }
    posted = got; settings = got.settings; extra = { mode: got.mode, wb: got.wb, grain: got.grain, sharpness: got.sharpness }; base = 'picture'; arrange(); changed(true);
  }

  // ---------------------------------------------------------------- the fit, out of the page's way
  function start() {
    const files = PARTS.concat('lut.js').map((f) => { const inline = document.querySelector(`script[data-src="${f}"]`); return inline ? inline.textContent : `importScripts(${JSON.stringify(new URL(f, location.href).href)});`; });
    files.push("onmessage = (e) => { try { const r = Fit.fit(LUT.target(e.data), (p) => postMessage({ part: 0.9 * p })); r.sliders = Sliders.fit(r.block, { mono: !!r.mono }).sliders; postMessage(r); } catch (err) { postMessage({ error: err.message }); } };");
    const url = URL.createObjectURL(new Blob([files.join('\n')], { type: 'text/javascript' })), w = new Worker(url); URL.revokeObjectURL(url); return w;
  }
  function stop() { clearTimeout(wait); if (worker) worker.terminate(); worker = null; }
  function changed(redraw) {
    stop(); block = camera = null; mono = '';
    if (redraw) draw();
    wanted = layers.some((l) => l.amount > 0) ? LUT.wanted(look()) : null; result(); drawPreview();
    if (wanted) wait = setTimeout(fit, 500);
  }
  function fit() {
    const done = (r) => {
      if (r.part !== undefined) { $('lutbar').value = r.part; return; }
      worker = null; if (r.error) { tell(`The LUT could not be converted: ${r.error}`, true); result(); return; }
      block = r.block; mono = r.mono; sliders = r.sliders || Sliders.fit(block, { mono: !!mono }).sliders; camera = LUT.camera(block); result(); drawPreview();
    };
    try { const w = worker = start(); w.onmessage = (e) => { if (worker === w) { if (e.data.part === undefined) w.terminate(); done(e.data); } }; w.onerror = (e) => { e.preventDefault(); if (worker === w) { w.terminate(); here(done); } }; w.postMessage(look()); } catch (e) { here(done); }
    result();
  }
  // A page that may not start a worker: the browser stands still until it is done
  const here = (done) => { worker = { terminate() { clearTimeout(wait); } }; wait = setTimeout(() => done(Fit.fit(LUT.target(look()))), 50); };

  // ---------------------------------------------------------------- what the page shows
  function draw() {
    const ul = $('luts'); ul.replaceChildren();
    layers.forEach((l, k) => {
      const out = el('output', {}, `${l.amount}%`), range = el('input', { type: 'range', min: 0, max: 100, step: 5, value: l.amount, 'aria-label': `Strength of ${l.name}`, oninput: () => { l.amount = Number(range.value); out.textContent = `${l.amount}%`; changed(); } });
      ul.append(el('li', {}, el('div', { class: 'lutname' }, el('strong', {}, `${layers.length > 1 ? `${k + 1}. ` : ''}${l.name}`),
        el('span', { class: 'tools' }, ...(k ? [el('button', { type: 'button', 'aria-label': `Move ${l.name} up`, onclick: () => { [layers[k - 1], layers[k]] = [l, layers[k - 1]]; changed(true); } }, '↑')] : []),
          el('button', { type: 'button', 'aria-label': `Remove ${l.name}`, onclick: () => { layers.splice(k, 1); changed(true); } }, '×'))),
      el('label', { class: 'row' }, el('span', {}, 'Strength'), range, out)));
    });
    $('lutorder').hidden = layers.length < 2; $('lutbase').value = base; $('lutset').hidden = base !== 'picture';
    const said = layers[0] && layers[0].lut.base;
    $('lutwhy').textContent = !layers.length ? '' : said ? `${layers[0].name} says so itself. Change it only if its maker says otherwise.` : 'The file does not say. Check what its maker writes: the wrong choice gives a flat or a far too strong picture.';
    const grid = $('lutsliders'); grid.replaceChildren(...SETTINGS.map(([key, label]) => slider(label, () => settings[key], (v) => { settings[key] = v; refit(); }, 5)));
  }
  const refit = () => changed();
  function result() {
    const ready = !!block, busy = !!wanted && !ready;
    $('lutbar').hidden = !busy; if (busy && !worker) $('lutbar').value = 0;
    $('lutsave').disabled = $('lutrecipe').disabled = !ready; recipes(); $('lutviews').hidden = tabNow !== 'luts';
    const far = $('lutclose'); far.replaceChildren();
    if (!wanted) { far.append(el('p', { class: 'hint' }, 'Add a LUT to see how close the camera can get to it.')); return; }
    if (!ready) { far.append(el('p', {}, 'Working out the camera\'s version. This takes about ten seconds.')); return; }
    const c = LUT.closeness([...(photos || []), ...(srcData ? [few(srcData)] : [])], wanted, camera), word = c.mean < 1 ? 'Very close' : c.mean < 2 ? 'Close' : c.mean < 3 ? 'Similar, with differences you can see' : 'Only roughly like the LUT';
    far.append(el('p', {}, el('strong', {}, word)), el('p', {}, `On average the colours are ${c.mean.toFixed(1)} away from the LUT's, and 19 of 20 are within ${c.high.toFixed(1)}.${c.worst && c.worst[1] >= 1 ? ` Furthest off: ${c.worst[0]} (${c.worst[1].toFixed(1)}).` : ''}`),
      el('p', { class: 'hint' }, `Measured on the sample photos and the one shown, in CIEDE2000: below 1 is hard to see, above 3 is plain.${mono ? ' This is a black and white look.' : ''}`),
      el('p', { class: 'hint' }, 'This compares with a calculation of what the camera does. A real photo will differ a little more, most of all in deep shadows.'));
    const more = extra && [extra.wb && `white balance ${['A', 'G'].map((n, k) => (extra.wb[k] ? `${extra.wb[k] < 0 ? { A: 'B', G: 'M' }[n] : n}${Math.abs(extra.wb[k])}` : '')).filter(Boolean).join(' ')}`, extra.grain && `grain ${extra.grain}`, extra.sharpness && `sharpness ${extra.sharpness}`].filter(Boolean);
    $('lutextra').textContent = more && more.length ? `The posted recipe also sets ${more.join(', ')}. They go into the recipe, and are not in a film file. The steps of the two cameras are not the same size, so adjust to taste.` : '';
  }
  const recipes = () => $('lutfrom').replaceChildren(el('option', { value: '' }, 'Or one of your recipes…'), ...films.map((f, k) => el('option', { value: k }, f.name || '(no name)')));
  const few = (d) => { const n = d.width * d.height, step = Math.max(1, Math.floor(n / 4000)), o = new Uint8ClampedArray(4 * Math.ceil(n / step)); for (let i = 0, k = 0; i < n; i += step, k += 4) o.set(d.data.subarray(4 * i, 4 * i + 4), k); return o; };
  async function samples() {
    photos = []; const c = el('canvas', { width: 72, height: 48 }), ctx = c.getContext('2d', { willReadFrequently: true });
    for (const [id] of SAMPLES) { const img = new Image(); img.src = samplePath(id); try { await img.decode(); ctx.drawImage(img, 0, 0, 72, 48); photos.push(ctx.getImageData(0, 0, 72, 48).data); } catch (e) { /* without this one */ } }
    result();
  }
  /** The picture as the view shows it (app.js, drawPreview) */
  function paint(src, ctx) {
    const { width: w, height: h } = src, out = ctx.createImageData(w, h), d = out.data, s = src.data, p = [0, 0, 0], a = [0, 0, 0], b = [0, 0, 0], edge = Math.round(w * split), at = camera ? view : 'want';
    if (!wanted || at === 'before') { ctx.putImageData(src, 0, 0); return; }
    for (let i = 0, k = 0; k < w * h; k++, i += 4) {
      p[0] = s[i] / 255; p[1] = s[i + 1] / 255; p[2] = s[i + 2] / 255; d[i + 3] = 255;
      if (at === 'off') { const e = Math.min(1, ISP.de2000(ISP.lab(LUT.sample(wanted, p, a), a), ISP.lab(LUT.sample(camera, p, b), b)) / 10); d[i] = 255 * Math.min(1, 2 * e); d[i + 1] = 255 * Math.max(0, 2 * e - 1); continue; }
      LUT.sample(at === 'want' || (at === 'split' && k % w < edge) ? wanted : camera, p, a); d[i] = 255 * a[0]; d[i + 1] = 255 * a[1]; d[i + 2] = 255 * a[2];
    }
    ctx.putImageData(out, 0, 0);
    const size = Math.round(w / 50), label = (text, x, side) => { ctx.font = `600 ${size}px sans-serif`; ctx.textAlign = side; const m = ctx.measureText(text).width + size; ctx.fillStyle = 'rgba(0,0,0,.6)'; ctx.fillRect(side === 'left' ? x : x - m, size / 2, m, size * 1.7); ctx.fillStyle = '#fff'; ctx.fillText(text, side === 'left' ? x + size / 2 : x - size / 2, size * 1.7); };
    if (at === 'split') { ctx.fillStyle = '#fff'; ctx.fillRect(edge - 1, 0, 2, h); label('LUT', size / 2, 'left'); label('OM-5', w - size / 2, 'right'); }
  }

  // ---------------------------------------------------------------- out
  const name = () => $('lutname').value.trim();
  function saveFilm() {
    const bad = problem(name()); if (bad) { tell(bad, true); return; }
    const file = `${stem(name())}.ISP`; download(ISP.writeFile(name(), block, { fitter: 'looklab', variant: 'best', matrix: 1, domain: 'lin' }), file);
    tell(`${file} saved. Put it in the folder OMKIT/FILMLOOK on the SD card. In Studio it is in the Film list as ${stem(name())}. A recipe does not need it.`);
  }
  function addRecipe() {
    const bad = nameProblem(name()); if (bad) { tell(bad, true); return; }
    try {
      const n = PhotoCode.note({ ...blank(name()), ...(extra ? { wb: extra.wb, grain: extra.grain, sharpness: extra.sharpness, ...(extra.mode ? { wb_mode: extra.mode } : {}) } : {}) });
      n.film = Films.add({ name: name(), block, sliders, mono: !!mono, rgb: Films.band(block) }); addOn(n.film, n);
      say(`${name()} is added. Its colours are saved with it: edit it like any other recipe.`);
    } catch (e) { tell(e.message, true); }
  }

  function begin() {
    Object.entries(LUT.BASES).forEach(([id, b]) => $('lutbase').append(el('option', { value: id }, b.name)));
    $('lutfiles').onchange = (e) => { const list = [...e.target.files]; e.target.value = ''; if (list.length) take(list); };
    $('lutfrom').onchange = (e) => { const f = films[e.target.value]; e.target.value = ''; if (f) takeRecipe(f); };
    $('lutbase').onchange = (e) => { base = e.target.value; changed(true); };
    $('lutapply').onclick = usePosted; $('lutsave').onclick = saveFilm; $('lutrecipe').onclick = addRecipe;
    $('lutclear').onclick = () => { layers = []; posted = extra = null; named = false; settings = { ...LUT.PLAIN }; base = 'picture'; $('luttext').value = $('lutname').value = ''; tell(''); changed(true); };
    $('lutname').oninput = () => { named = true; const p = nameProblem(name()); tell(p || '', !!p); };
    $('lutview').onchange = (e) => { view = e.target.value; drawPreview(); };
    const drop = (on) => (e) => { if (![...e.dataTransfer.types].includes('Files')) return; e.preventDefault(); document.body.classList.toggle('drop', on); };
    document.addEventListener('dragover', drop(true)); document.addEventListener('dragleave', drop(false));
    document.addEventListener('drop', (e) => { drop(false)(e); const list = [...e.dataTransfer.files]; if (list.some((f) => /\.cube$/i.test(f.name))) { show('luts'); take(list); } });
    const v = $('view'), move = (e) => { if (tabNow !== 'luts' || view !== 'split' || !camera || (e.type === 'pointermove' && !e.buttons)) return; const r = v.getBoundingClientRect(); split = Math.max(0, Math.min(1, (e.clientX - r.left) / r.width)); drawPreview(); };
    v.addEventListener('pointerdown', move); v.addEventListener('pointermove', move);
    draw(); result();
  }
  return { begin, take, paint, result, samples: () => { if (!photos) samples(); } };
})();
