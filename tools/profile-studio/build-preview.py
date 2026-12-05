"""Build the standalone Profile Studio browser preview from its live modules."""
from base64 import b64encode
import json
from pathlib import Path
import re
import sys

studio = Path(__file__).resolve().parent
looklab = studio.parents[1] / "looklab"

def data_url(mime, data):
    return f"data:{mime};base64," + b64encode(data).decode()

imports = {}
for module in studio.glob("*.mjs"):
    if module.name.endswith(".test.mjs"):
        continue
    source = re.sub(r"from '\./([\w-]+)\.mjs'", r"from 'studio/\1'", module.read_text())
    source = source.replace("../../looklab/samples/taxi.jpg",
                            data_url("image/jpeg", (looklab / "samples/taxi.jpg").read_bytes()))
    imports["studio/" + module.stem] = data_url("text/javascript", source.encode())
html = (studio / "index.html").read_text()
html = html.replace('<link rel="stylesheet" href="studio.css">',
                    "<style>" + (studio / "studio.css").read_text() + "</style>")
html = html.replace('src="../../looklab/preview.js"',
                    'src="' + data_url("text/javascript", (looklab / "preview.js").read_bytes()) + '"')
html = html.replace('<script type="module" src="studio.mjs"></script>',
                    '<script type="importmap">' + json.dumps({"imports": imports}) +
                    '</script><script type="module">import "studio/studio";</script>')
Path(sys.argv[1]).write_text(html)
