"""The Picture Mode column's graphic icons (tools/mkcolicons.py) and the bitmap tooling they use (dev10)."""
import json
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from oly_ui_bitmap import art_rows, pack_bitmap, packed_size, unpack_bitmap  # noqa: E402


class ColIcons(unittest.TestCase):
    def setUp(self):
        out = subprocess.run([sys.executable, str(ROOT / 'tools/mkcolicons.py')], capture_output=True, text=True,
                             check=True).stdout
        self.icons = json.loads(out)

    def test_generator_matches_patch_json(self):
        """patch.json's art is the generator's output (re-run tools/oly_resource_recipe.py --replace-art after
        changing the drawing)."""
        spec = json.loads((ROOT / 'firmware/om5ii/patch.json').read_text())
        sprites = {s['ids'][0]: s for s in spec['resource_aliases'][0]['artwork']['sprites']}
        for name, image in (('split', '0x3e84'), ('rgb', '0x3e86'), ('mix', '0x3e87')):
            self.assertEqual(sprites[image].get('art'), self.icons[name], name)

    def test_om_icon_values_only(self):
        for name, art in self.icons.items():
            rows = art_rows(art)
            self.assertEqual((len(rows[0]), len(rows)), (66, 50), name)
            self.assertLessEqual({v for row in rows for v in row}, {0, 7, 10, 11, 12}, name)

    def test_padding_round_trip(self):
        for name, art in self.icons.items():
            rows = art_rows(art)
            plain = pack_bitmap(rows)
            for extra in (0, 2, 3, 5, 6, 8, 40):
                size = len(plain) + extra
                if not any(packed_size(t) == size - 4 for t in range(1, 66 * 50 + 1)):
                    continue
                padded = pack_bitmap(rows, size)
                self.assertEqual(len(padded), size, (name, extra))
                self.assertEqual(unpack_bitmap(padded, 0), rows, (name, extra))

    def test_bad_art_refused(self):
        with self.assertRaises(ValueError):
            art_rows(['..x..'])
        with self.assertRaises(ValueError):
            art_rows(['...', '..'])


if __name__ == '__main__':
    unittest.main()
