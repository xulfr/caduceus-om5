"""omkit/emu/pick.py names only cases that exist, and places a changed line by the function it is in. No emulator needed."""
import importlib.util
from pathlib import Path
import re
import unittest

EMU = Path(__file__).resolve().parents[1] / 'omkit/emu'
spec = importlib.util.spec_from_file_location('pick', EMU / 'pick.py')
pick = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pick)


class Pick(unittest.TestCase):
    def test_every_named_case_exists(self):
        strip = {p.stem for p in (EMU / 'strip').glob('*.json')}
        used = {c for _, cases in pick.AREAS for c in cases.split()} | set(pick.WIDE.split())
        used |= {c for _, cases in pick.FILES for c in cases[0].split()}
        self.assertEqual(used - strip, set())
        for at, runner in ((1, 'run_pmto.py'), (2, 'run_scp.py')):
            there = set(re.findall(r"(?m)^    '([\w-]+)':", (EMU / runner).read_text()))
            self.assertEqual({c for _, cases in pick.FILES for c in cases[at].split()} - there, set())

    def test_names(self):
        text = '#define A 1\nstatic const char *su_num(int v)\n{\n    return 0;\n}\nstatic const short pos[2]={1,2};\nint f(int a){return a;}\n'
        self.assertEqual([n for _, n in pick.names_in(text)], ['#define A 1', 'su_num', 'pos', 'f'])

    def test_the_handover_names_the_tested_commit(self):
        self.assertRegex(pick.tested(), r'^[0-9a-f]{7,40}$')


if __name__ == '__main__':
    unittest.main()
