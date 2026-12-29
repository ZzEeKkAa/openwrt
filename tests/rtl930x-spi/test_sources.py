#!/usr/bin/env python3
"""Checks that the patches of kmod-rtl930x-spi fit the switch drivers of the
realtek target, and that the module contains all files of these drivers."""

import re
import subprocess
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent


class Sources(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.sources = Path(temp.name) / "sources"
        cls.prepare = subprocess.run(
            [HERE / "prepare.sh", cls.sources], capture_output=True, text=True)

    def test_patches_apply(self):
        self.assertEqual(
            self.prepare.returncode, 0, self.prepare.stdout + self.prepare.stderr)
        self.assertEqual(list(self.sources.rglob("*.rej")), [])

    def test_every_source_file_is_built(self):
        """A file that OpenWrt adds must get into the Makefile of the module."""
        makefile = (self.sources / "Makefile").read_text()
        objects = set(re.findall(r"[\w/-]+(?=\.o\b)", re.sub(r"(?m)^#.*", "", makefile)))
        files = {str(f.relative_to(self.sources).with_suffix(""))
                 for f in self.sources.rglob("*.c")}
        self.assertTrue(files)
        self.assertEqual(files - objects, set())


if __name__ == "__main__":
    unittest.main()
