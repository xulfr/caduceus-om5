// Pictures of the strip's frames (run_strip.py --frames, sess.mjs --strip): node strip-frames.cjs DIR [OUT] draws every NN-token.bin of
// DIR over a grey ground as NN-token.png in OUT (default DIR), with the canvas player of tools/shelf. Needs Playwright.
const fs = require('fs'), path = require('path'), { chromium } = require('playwright');
(async () => {
  const [, , dir, out = dir] = process.argv;
  const names = fs.readdirSync(dir).filter((f) => f.endsWith('.bin')).sort();
  fs.mkdirSync(out, { recursive: true });
  const b = await chromium.launch(), p = await b.newPage();
  await p.setContent('<canvas width=720 height=480></canvas>');
  await p.addScriptTag({ path: path.join(__dirname, '../shelf/editor-canvas.js') });
  for (const n of names) {
    const png = await p.evaluate((fr) => {
      const c = document.querySelector('canvas'), x = c.getContext('2d'), d = Uint8Array.from(atob(fr), (ch) => ch.charCodeAt(0));
      x.fillStyle = '#6b7178'; x.fillRect(0, 0, 720, 480);
      replayFrame(x, { frame_bytes: () => d.length, frame_data: () => 0, memory: d });
      return c.toDataURL('image/png');
    }, fs.readFileSync(path.join(dir, n)).toString('base64'));
    fs.writeFileSync(path.join(out, n.replace(/\.bin$/, '.png')), Buffer.from(png.split(',')[1], 'base64'));
  }
  await b.close();
  console.log(`${names.length} frames`);
})();
