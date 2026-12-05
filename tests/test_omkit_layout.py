"""Static rules for omkit/ (docs/OMKIT-CONVERSION-ROADMAP.md, "Rules for the conversion"). No toolchain needed.

- OMKit is a pin plus a numbered git-am patch queue, and omkit/expected.json describes that same pin and queue.
- A Caduceus module holds no firmware address and includes only OMKit's public SDK headers or its own files:
  firmware addresses live only in OMKit's driver, in a patch.
- Every card template names every module in [modules].
"""
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
OMKIT = ROOT / 'omkit'
# A 32-bit literal in the camera's code, data or uncached ranges (0x5..., 0x6..., 0xa..., 0xb..., 0xc...).
FW_ADDRESS = re.compile(r'\b0[xX][5-6a-cA-C][0-9a-fA-F]{7}\b')
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.M)
DRIVER_ONLY = {'omk_drv.h'}
# The portable shelf (Codex's; firmware/om5ii/cardblock/c/shelf): modules may include it by this relative path
SHARED = ROOT / 'firmware/om5ii/cardblock/c/shelf'
SHARED_PREFIX = '../../../firmware/om5ii/cardblock/c/shelf/'


def modules():
    return sorted(p for p in (OMKIT / 'modules').iterdir() if p.is_dir())


class OmkitLayoutTests(unittest.TestCase):
    def test_pin_is_a_full_commit(self):
        self.assertRegex((OMKIT / 'OMKIT_PIN').read_text().strip(), r'^[0-9a-f]{40}$')

    def test_patch_queue_is_numbered_git_am(self):
        names = sorted(p.name for p in (OMKIT / 'patches').glob('*.patch'))
        self.assertTrue(names, 'no patches')
        for i, name in enumerate(names, 1):
            self.assertTrue(name.startswith('%04d-' % i), name)
            self.assertTrue((OMKIT / 'patches' / name).read_text().startswith('From '), name)

    def test_expected_matches_pin_and_queue(self):
        expected = json.loads((OMKIT / 'expected.json').read_text())
        self.assertEqual(expected['omkit_pin'], (OMKIT / 'OMKIT_PIN').read_text().strip())
        self.assertEqual(expected['patches'], sorted(p.name for p in (OMKIT / 'patches').glob('*.patch')))
        for mod in modules():
            self.assertIn(mod.name.upper() + '.OMM', expected['files'])

    def test_modules_hold_no_firmware_addresses(self):
        for mod in modules():
            for src in sorted(mod.glob('*.[ch]')):
                text = src.read_text()
                self.assertEqual(FW_ADDRESS.findall(text), [], f'{src.relative_to(ROOT)}: firmware address')

    def test_modules_include_only_the_public_sdk(self):
        for mod in modules():
            own = {p.name for p in mod.glob('*.h')}
            for src in sorted(mod.glob('*.[ch]')):
                for header in INCLUDE.findall(src.read_text()):
                    ok = (header in own or (header.startswith('omk_') and header not in DRIVER_ONLY) or
                          header.startswith(SHARED_PREFIX))
                    self.assertTrue(ok, f'{src.relative_to(ROOT)}: includes {header}')

    def test_shared_shelf_code_is_portable(self):
        """The portable shelf (Codex's, used by the legacy card block and by CADCOLOR) holds no firmware address and
        includes nothing but its own files and the C library's fixed-width types"""
        for src in sorted(SHARED.glob('*.[ch]')) + [SHARED.parent / 'roll_font.h']:
            text = src.read_text()
            self.assertEqual(FW_ADDRESS.findall(text), [], f'{src.relative_to(ROOT)}: firmware address')
            for header in INCLUDE.findall(text):
                self.assertTrue(header in {'stdint.h', '../roll_font.h'} or (SHARED / header).is_file(),
                                f'{src.relative_to(ROOT)}: includes {header}')

    def test_upstream_modules_are_listed(self):
        expected = json.loads((OMKIT / 'expected.json').read_text())
        for line in (OMKIT / 'UPSTREAM_MODULES').read_text().splitlines():
            if line.strip() and not line.startswith('#'):
                name, version = line.split()[:2]
                self.assertRegex(version, r'^[0-9]+(\.[0-9]+)*$')
                self.assertIn(name.upper() + '.OMM', expected['files'])

    def test_cards_name_every_module(self):
        cards = sorted((OMKIT / 'cards').glob('*.ini'))
        self.assertTrue(cards)
        for ini in cards:
            section = re.search(r'^\[modules\]\n(.*?)(?=^\[|\Z)', ini.read_text(), re.M | re.S)
            self.assertIsNotNone(section, ini.name)
            named = {line.split('=')[0].strip() for line in section.group(1).splitlines() if '=' in line}
            for mod in modules():
                self.assertIn(mod.name.upper(), named, f'{ini.name} does not name {mod.name.upper()}')

    def test_looks_fixture_matches_the_legacy_writer(self):
        import subprocess, sys
        r = subprocess.run([sys.executable, str(ROOT / 'tools/dev/mklooks_fixture.py'), '--check'],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertEqual(r.returncode, 0, r.stdout)


if __name__ == '__main__':
    unittest.main()
