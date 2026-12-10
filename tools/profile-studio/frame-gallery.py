"""Render frames captured by test_studioflow in a self-contained camera gallery."""
from base64 import b64encode
from pathlib import Path
import argparse
import json

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("frames", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()
# Titles for the frames test_studioflow names; any other captured frame is listed under its file name
titles = {"library": "Library", "hue": "Sector hue", "tone": "Tone curve", "name": "Save new recipe",
          "manage": "Manage copy", "delete": "Delete copy", "rename": "Rename copy",
          "library-deleted": "Applied copy deleted", "mono-library": "Mono library",
          "mono-editor": "Mono editor", "mono-manage": "Mono manage"}
replay = (Path(__file__).resolve().parents[1] / "shelf/editor-canvas.js").read_text()
frames = {titles.get(f.stem, f.stem): b64encode(f.read_bytes()).decode()
          for f in sorted(args.frames.glob("*.bin"))}
if not frames:
    raise SystemExit(f"no frames in {args.frames}: run test_studioflow with STUDIO_FRAME_DIR set")
args.output.write_text("""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Caduceus camera frames</title>
<style>*{box-sizing:border-box}body{background:#101410;color:#f3eddb;font:1rem system-ui;max-width:770px;margin:auto;padding:22px}
canvas{width:100%;height:auto;border:1px solid #434941}nav{display:flex;gap:8px;flex-wrap:wrap;margin:12px 0}
button{font:inherit;border:1px solid #737965;border-radius:4px;background:#191f18;color:inherit;padding:.55em .85em}
button[aria-pressed=true]{color:#181c14;background:#dec888}</style>
<h1>Caduceus on the OM-5 Mark II</h1><nav aria-label="Camera screens"></nav>
<canvas width="720" height="480" aria-label="Camera frame"></canvas>
<p>Captured from the camera module in a host test. Select a screen to inspect its controls.</p>
<script>""" + replay + "\nconst frames=" + json.dumps(frames) + """;
const nav=document.querySelector('nav'),canvas=document.querySelector('canvas');
for(const [name,encoded] of Object.entries(frames)){
  const b=document.createElement('button');b.textContent=name;nav.append(b);
  b.onclick=()=>{const data=Uint8Array.from(atob(encoded),c=>c.charCodeAt(0));
    replayFrame(canvas.getContext('2d'),{frame_bytes:()=>data.length,frame_data:()=>0,memory:data});
    for(const el of nav.children)el.setAttribute('aria-pressed',el===b);canvas.setAttribute('aria-label',name);
  };
}
nav.firstChild.click();
</script></html>""")
