"""The Color Mix model (tests/colour_mix.py) against the OM-3 project's, and the cell format."""
import random
import unittest
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import colour_mix as cm  # noqa: E402

OM3 = Path('/home/user/androidfanman/caduceus-om3/research/colourmix/model.py')


class ColourMix(unittest.TestCase):
    def test_rows_and_round_trip(self):
        rng = random.Random(3)
        for _ in range(200):
            v = [rng.randint(-7, 7) for _ in range(6)]
            self.assertEqual(cm.unpack(cm.pack(v)), v)
            self.assertTrue(all(sum(r) == 256 for r in cm.matrix(v)), 'greys stay grey')
        self.assertEqual(cm.matrix([0] * 6), [[256, 0, 0], [0, 256, 0], [0, 0, 256]])
        self.assertIsNone(cm.unpack(0x123456))

    @unittest.skipUnless(OM3.is_file(), 'the OM-3 checkout is not here')
    def test_against_om3_model(self):
        ns = {}
        exec(compile(OM3.read_text(), str(OM3), 'exec'), ns)
        rng = random.Random(9)
        for _ in range(200):
            v = [rng.randint(-7, 7) for _ in range(6)]
            self.assertEqual(ns['matrix'](v), cm.matrix(v), v)


if __name__ == '__main__':
    unittest.main()
