"""Run the browser-independent LookLab cube and fit checks with Node."""
from pathlib import Path
import subprocess
import unittest


class CubeStackTests(unittest.TestCase):
    def test_cube_stack(self):
        script = Path(__file__).with_name("cube_stack.cjs")
        result = subprocess.run(
            ["node", "--test", str(script)], capture_output=True, text=True, check=False
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
