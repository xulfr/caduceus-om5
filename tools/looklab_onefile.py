#!/usr/bin/env python3
"""LookLab as one HTML file, to open from a folder before the site has it: python3 tools/looklab_onefile.py OUT.html"""
import base64
import json
import re
import sys
from pathlib import Path

LAB = Path(__file__).resolve().parents[1] / 'looklab'


def script(m):
    text = (LAB / m[1]).read_text()
    if m[1] == 'app.js':
        ask = "(await (await fetch('films.json')).json())"
        assert text.count(ask) == 1
        text = text.replace(ask, '(' + (LAB / 'films.json').read_text() + ')')
        assert text.count('`samples/${id}.jpg`') == 1
        photos = {f.stem: 'data:image/jpeg;base64,' + base64.b64encode(f.read_bytes()).decode() for f in (LAB / 'samples').glob('*.jpg')}
        text = text.replace('`samples/${id}.jpg`', '(' + json.dumps(photos) + ')[id]')
    return f'<script data-src="{m[1]}">\n' + re.sub(r'</(script)', r'<\\/\1', text) + '</script>'


page = (LAB / 'index.html').read_text()
page = page.replace('<link rel="stylesheet" href="../pages/site/site.css">', '<style>' + (LAB / '../pages/site/site.css').read_text() + '</style>')
page = re.sub(r'<script src="([\w.-]+)"></script>', script, page)
Path(sys.argv[1]).write_text(page)
