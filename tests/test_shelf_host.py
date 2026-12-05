"""Exercise shelf transitions and resolved recipe matching on the host."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'firmware/om5ii/cardblock/c/shelf'


class ShelfHostTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'), 'host C compiler unavailable')
    def test_shelf(self):
        with tempfile.TemporaryDirectory() as tmp:
            test = Path(tmp) / 'shelf-test'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            ROOT / 'tests/test_shelf.c', SRC / 'bank.c', SRC / 'shelf.c',
                            '-o', test], check=True)
            subprocess.run([test], check=True)
