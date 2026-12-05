"""Host contract tests for the proposed OMKit drawing and visit services."""
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent / 'tools/shelf'


@unittest.skipUnless(shutil.which('cc'), 'host C compiler unavailable')
class PhaseSix(unittest.TestCase):
    def test_visit_writes_and_display_list(self):
        # Import the shelf tools together so the sibling build module is unambiguous.
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            subprocess.run([sys.executable, TOOLS / 'measure.py'], check=True,
                           stdout=subprocess.DEVNULL)
            spec = importlib.util.spec_from_file_location('shelf_build', TOOLS / 'build.py')
            build = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(build)
            (folder / 'fixture.h').write_text(build.fixture(build.BANK.read_bytes()))
            binary = folder / 'visit-test'
            subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-I',folder,
                            '-I',build.SRC,HERE/'test_shelf_phase6.c',TOOLS/'visit.c',
                            TOOLS/'frames.c',*[build.SRC/f for f in
                                ('display.c','draw.c','bank.c','shelf.c')],'-o',binary],check=True)
            subprocess.run([binary],check=True)
