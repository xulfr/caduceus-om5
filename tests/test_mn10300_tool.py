"""tools/dev/mn10300.py: a bundle is unpacked only when its SHA-256 matches. No compiler or network needed."""
import hashlib
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools/dev'))
import mn10300


class BundleTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        root = Path(self.tmp.name)
        (root / 'mn10300').mkdir()
        (root / 'mn10300/marker').write_text('x')
        self.bundle, self.prefix = root / 'b.tar.xz', root / 'opt/mn10300'
        with tarfile.open(self.bundle, 'w:xz') as archive:
            archive.add(root / 'mn10300', 'mn10300')

    def test_matching_sum_unpacks(self):
        mn10300.unpack(self.bundle, hashlib.sha256(self.bundle.read_bytes()).hexdigest(), self.prefix)
        self.assertEqual((self.prefix / 'marker').read_text(), 'x')

    def test_other_sum_is_refused(self):
        with self.assertRaises(ValueError):
            mn10300.unpack(self.bundle, '0' * 64, self.prefix)
        self.assertFalse(self.prefix.exists())

    def test_no_compiler_does_not_work(self):
        self.assertFalse(mn10300.works(self.prefix))


if __name__ == '__main__':
    unittest.main()
