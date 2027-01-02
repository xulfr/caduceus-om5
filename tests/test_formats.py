import json
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from card.mklooks import looks_bin


class OtherCamerasTests(unittest.TestCase):
    """looklab/bank.js: the OM-3's and E-P7's files. The files the two projects released were read and written back byte for
    byte when this was made (docs/FORMATS.md); they are not kept here. Also the recipes in photos and in the recipe files"""

    def test_bank(self):
        out = subprocess.run(['node', str(ROOT / 'tests/bank_test.cjs')], text=True, capture_output=True)
        self.assertEqual((out.returncode, out.stdout.strip()), (0, 'ok'), out.stderr)


class LutTests(unittest.TestCase):
    """looklab/isp.js, fit.js, lut.js: .cube LUTs into the camera's colour tables"""

    def test_luts(self):
        out = subprocess.run(['node', str(ROOT / 'tests/lut_test.cjs')], text=True, capture_output=True)
        self.assertEqual((out.returncode, out.stdout.strip()), (0, 'ok'), out.stderr)


class FilmTests(unittest.TestCase):
    """looklab/filmpack.js, tables.js, sliders.js, films.js, preview.js: a recipe that carries its film, as sliders and back"""

    def test_films(self):
        out = subprocess.run(['node', str(ROOT / 'tests/film_test.cjs')], text=True, capture_output=True)
        self.assertEqual((out.returncode, out.stdout.strip()), (0, 'ok'), out.stderr)


class LegacyLooksTests(unittest.TestCase):
    """card/mklooks.py writes the look file of the releases up to v0.3.0-alpha1 (their build and return tools use it)"""
    def test_starter(self):
        by_name = {f['name']: f for f in json.loads((ROOT / 'looklab/films.json').read_text())['films']}
        starter = [by_name[n] for n in json.loads((ROOT / 'card/starter.json').read_text())]
        self.assertEqual(looks_bin(starter), (ROOT / 'releases/v0.1.0-alpha1/LOOKS.BIN').read_bytes())

    def test_invalid_input(self):
        for bad in ({'name': ''}, {'name': ' thirteen chars'}, {'name': ' Film'}, {'name': 'é'}, {'name': '@A034@'},
                    {'sat': [6] * 12}, {'hue': [0] * 13}, {'light': [0.5] * 12}, {'contrast': True}, {'shading': 6}, {'wb': []},
                    {'wb': [8, 0]}, {'wb_mode': 'tungsten'}, {'wb_mode': 'kelvin', 'kelvin': 3250}, {'wb_mode': 'kelvin'}, {'kelvin': 3200}):
            with self.subTest(bad=bad), self.assertRaises((ValueError, UnicodeError)):
                looks_bin([{'name': 'Test', **bad}])
        for films in ([], [{'name': 'Test'}] * 11):
            with self.assertRaises(ValueError):
                looks_bin(films)


if __name__ == '__main__':
    unittest.main()
