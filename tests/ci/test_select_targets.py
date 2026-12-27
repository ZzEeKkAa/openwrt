import subprocess
import sys
import unittest
from pathlib import Path

from select_targets import matrix, select

NAMES = ["qualcommax/ipq60xx", "qualcommax/ipq807x", "realtek/rtl838x", "realtek/rtl930x"]


class SelectTargets(unittest.TestCase):
    def test_one(self):
        self.assertEqual(select(NAMES, ["qualcommax/ipq807x"]), ([NAMES[1]], [NAMES[1]]))

    def test_target(self):
        self.assertEqual(select(NAMES, ["realtek"]), (NAMES[2:], [NAMES[2]]))

    def test_all(self):
        self.assertEqual(select(NAMES, ["all"]), ([NAMES[0], NAMES[2]],) * 2)

    def test_several(self):
        self.assertEqual(select(NAMES, ["realtek/rtl930x", "qualcommax/ipq807x", "realtek"]),
                         ([NAMES[3], NAMES[1], NAMES[2]], [NAMES[3], NAMES[1]]))

    def test_unknown(self):
        for choice in ("real", "realtek/", "realtek/none", "", "/"):
            with self.assertRaises(ValueError):
                select(NAMES, [choice])
        with self.assertRaises(ValueError):
            select(NAMES, [])

    def test_command(self):
        def run(*choices):
            script = Path(__file__).with_name("select_targets.py")
            return subprocess.run([sys.executable, script, *choices], text=True,
                                  input="b/two arch\na/one arch\n", capture_output=True)
        self.assertEqual(run("b").stdout, 'targets=[{"target": "b", "subtarget": "two"}]\n'
                                          'patches=[{"target": "b", "subtarget": "two"}]\n')
        self.assertEqual(run().returncode, 1)
        self.assertIn("::error::unknown target: c", run("c").stderr)

    def test_matrix(self):
        self.assertEqual(matrix(["a/b"]), '[{"target": "a", "subtarget": "b"}]')


if __name__ == "__main__":
    unittest.main()
