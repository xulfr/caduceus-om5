// A sheet of one design: node nav_sheet.cjs OUT.png FRAMES PHOTO.jpg "Title" name="Caption" ... (frames of nav_designs.c, two a row; a@14+b: a drawn 14 px lower, b over it; a@160~430: only below line 430; a@160~430~80: and right of 80). Needs Playwright.
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
(async () => {
  const [, , out, dir, photo, title, ...items] = process.argv, e = (f) => fs.readFileSync(f).toString('base64');
  const cells = items.map((i) => { const k = i.indexOf('='); return [i.slice(0, k).split('+').map((n) => { const [f, y = '0'] = n.split('@'), [dy, from = '0', left = '0'] = y.split('~'); return [e(path.join(dir, f + '.bin')), +dy, +from, +left]; }), i.slice(k + 1)]; });
  const b = await chromium.launch(), p = await b.newPage();
  await p.setContent('<canvas></canvas>');
  await p.addScriptTag({ path: path.join(__dirname, '../shelf/editor-canvas.js') });
  const u = await p.evaluate(async ([ph, title, cells]) => {
    const im = new Image(); im.src = 'data:image/jpeg;base64,' + ph; await im.decode();
    const S = 1.4, W = 720 * S, H = 480 * S, G = 28, T = 84, L = 50, C = document.querySelector('canvas'), X = C.getContext('2d');
    C.width = 2 * W + 3 * G; C.height = T + Math.ceil(cells.length / 2) * (H + L + G);
    X.fillStyle = '#fff'; X.fillRect(0, 0, C.width, C.height); X.fillStyle = '#111'; X.font = '700 42px sans-serif'; X.fillText(title, G, 58);
    cells.forEach(([layers, cap], i) => {
      const x0 = G + (i % 2) * (W + G), y0 = T + (i >> 1) * (H + L + G), c = document.createElement('canvas'), x = c.getContext('2d'), k = Math.max(720 / im.width, 480 / im.height) * S;
      X.font = '27px sans-serif'; X.fillText(`${i + 1}. ${cap}`, x0, y0 + 34); c.width = W; c.height = H;
      x.drawImage(im, (W - im.width * k) / 2, (H - im.height * k) / 2, im.width * k, im.height * k); x.scale(S, S);
      for (const [f, y, from, left] of layers) {
        const d = Uint8Array.from(atob(f), (h) => h.charCodeAt(0));
        x.save(); x.beginPath(); x.rect(left, from, 720, 480 - from); x.clip(); x.translate(0, y); replayFrame(x, { frame_bytes: () => d.length, frame_data: () => 0, memory: d }); x.restore();
      }
      X.drawImage(c, x0, y0 + L);
    });
    return C.toDataURL('image/jpeg', 0.92);
  }, [e(photo), title, cells]);
  fs.writeFileSync(out, Buffer.from(u.split(',')[1], 'base64')); await b.close();
})();
