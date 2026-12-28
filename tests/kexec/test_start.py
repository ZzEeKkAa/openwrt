import hashlib
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

START = Path(__file__).resolve().parents[2] / "cr1000a/kexec/start.sh"
# Records its arguments. "-e" returns, as when the real one fails.
KEXEC = '#!/bin/sh\nprintf "%s\\n" "$*" >> calls\n[ "$1" != -l ] || exit ${LOAD_RESULT:-0}\n'


class Start(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.dir = Path(temp.name)
        shutil.copy(START, self.dir)
        (self.dir / "Image").write_text("kernel")
        (self.dir / "cr1000a.dtb").write_text("tree")
        (self.dir / "kexec").write_text(KEXEC)
        sums = [f"{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.name}\n"
                for f in sorted(self.dir.iterdir())]
        (self.dir / "sha256sums").write_text("".join(sums))

    def start(self, *args, **env):
        result = subprocess.run(["sh", self.dir / "start.sh", *args], cwd="/",
                                env={"PATH": "/usr/sbin:/usr/bin:/sbin:/bin", **env},
                                capture_output=True, text=True)
        calls = self.dir / "calls"
        return result, calls.read_text().splitlines() if calls.exists() else []

    def test_only_loads_by_default(self):
        result, calls = self.start()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len(calls), 1)
        self.assertTrue(calls[0].startswith("-l Image --dtb=cr1000a.dtb "))
        # Without this OpenWrt writes to a partition of the stock firmware
        self.assertIn("fstools_ignore_partname=1", calls[0])

    def test_starts_when_asked(self):
        result, calls = self.start("--now")
        self.assertEqual([call.split()[0] for call in calls], ["-l", "-e"])
        self.assertNotEqual(result.returncode, 0)  # it came back

    def test_does_not_start_what_was_not_loaded(self):
        result, calls = self.start("--now", LOAD_RESULT="1")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(len(calls), 1)

    def test_rejects_damaged_and_missing_files(self):
        for change in (lambda f: f.write_text("half"), Path.unlink):
            change(self.dir / "Image")
            result, calls = self.start("--now")
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(calls, [])

    def test_changes_nothing_unless_asked(self):
        _, calls = self.start()
        self.assertNotIn("keep_settings", calls[0])
        self.assertNotIn("default_lan_ip", calls[0])

    def test_passes_options_to_the_kernel(self):
        result, calls = self.start("--keep-settings", "--lan-ip", "192.168.3.1/24")
        self.assertEqual(len(calls), 1)
        self.assertTrue(calls[0].endswith(
            " fstools_ignore_partname=1 keep_settings=1 default_lan_ip=192.168.3.1/24"))
        # The printed command must not lose the options
        self.assertIn("start.sh --keep-settings --lan-ip 192.168.3.1/24 --now", result.stdout)

    def test_rejects_wrong_addresses(self):
        for address in ([], [""], ["--now"], ["192.168.3.1"], ["192.168.3.1/"],
                        ["192.168.3.1/24/8"], ["192.168.3.1/24 init=/bin/sh"]):
            result, calls = self.start("--lan-ip", *address)
            self.assertNotEqual(result.returncode, 0, address)
            self.assertEqual(calls, [], address)

    def test_rejects_unknown_options(self):
        result, calls = self.start("--nwo")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(calls, [])


if __name__ == "__main__":
    unittest.main()
