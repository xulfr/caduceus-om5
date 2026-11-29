"""tools/mkcardblock.py refuses a card block source that calls a firmware address set with `=`: GAS assembles such a
call's displacement as the address itself (found on the GPU probe's OM-Emu bench, 2026-11-29). No assembler needed."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import mkcardblock  # noqa: E402


def faults(text):
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / 'x.s'
        source.write_text(text)
        return mkcardblock.absolute_targets(source)


class AbsoluteTargets(unittest.TestCase):
    def test_call_to_image_equate_refused(self):
        self.assertEqual(len(faults('vg_x = 0x613dab09\n call vg_x,[d2,d3],12\n jmp vg_x\n beq vg_x\n')), 3)

    def test_equate_as_data_or_immediate_allowed(self):
        self.assertEqual(faults('TV_VIEW = 0x610c14a0\n cmp TV_VIEW,d0\n .long TV_VIEW\n'), [])

    def test_small_constants_and_linker_symbols_allowed(self):
        self.assertEqual(faults('SH_MODE = 4\nGPU_MAGIC = 0x31555047\n call vg_create_path,[d2,d3,a2,a3],36\n'), [])

    def test_committed_block_sources_clean(self):
        for source in sorted((ROOT / 'firmware/om5ii/cardblock').glob('*.s')):
            self.assertEqual(mkcardblock.absolute_targets(source), [], source.name)


if __name__ == '__main__':
    unittest.main()
