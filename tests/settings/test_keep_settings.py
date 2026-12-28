#!/usr/bin/env python3
"""Run 81_cr1000a_keep_settings in a temporary directory, with mount mocked."""
import subprocess
import tempfile
import unittest
from pathlib import Path

TOP = Path(__file__).resolve().parents[2]
PREINIT = "target/linux/qualcommax/ipq807x/base-files/lib/preinit/81_cr1000a_keep_settings"
MOCKS = r"""
cmdline_get_var() { [ "$1" != keep_settings ] || echo "$ARG"; }
board_name() { echo "$BOARD"; }
find_mmc_part() { [ "$1" != rootfs_data ] || echo "$PART"; }
mount() { echo "mount $*"; [ "$2" != "$BROKEN" ]; }
boot_hook_add() { hook="$1 $2"; }
"""


class KeepSettings(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.mnt = Path(temp.name) / "settings"
        self.kept = self.mnt / "ram-boot/etc"

    def run_hook(self, arg="1", board="verizon,cr1000a", part="/dev/mmcblk0p24", broken=""):
        script = (TOP / PREINIT).read_text().replace("/mnt/settings", str(self.mnt))
        script = script.replace("> /dev/kmsg", ">&2")
        result = subprocess.run(
            ["sh", "-c", MOCKS + script + '\n[ "$hook" = "initramfs cr1000a_keep_settings" ] && ${hook#* }'],
            text=True, check=True, capture_output=True,
            env={"ARG": arg, "BOARD": board, "PART": part, "BROKEN": broken,
                 "PATH": "/usr/bin:/bin"})
        return result.stdout.splitlines(), result.stderr

    def test_off_by_default_and_on_other_boards(self):
        for case in ({"arg": ""}, {"arg": "0"}, {"board": "qnap,301w"}):
            self.assertEqual(self.run_hook(**case), ([], ""))
            self.assertFalse(self.mnt.exists())

    def test_mounts_the_partition_then_etc(self):
        out, err = self.run_hook()
        kept = self.mnt / "ram-boot"
        self.assertEqual(out, [
            f"mount -t ext4 -o noatime /dev/mmcblk0p24 {self.mnt}",
            f"mount -t overlay -o lowerdir=/etc,upperdir={kept}/etc,workdir={kept}/work settings /etc"])
        self.assertEqual(err, "")
        self.assertTrue((kept / "work").is_dir())

    def test_keeps_settings_but_not_what_belongs_to_the_image(self):
        keep = ["config/network", "dropbear/dropbear_ed25519_host_key", "shadow", "apk/keys/mine"]
        drop = ["uci-defaults/10_x", "board.json", "board-base.json", "apk/world",
                "config/ubootenv", "fw_env.config"]
        for name in keep + drop:
            (self.kept / name).parent.mkdir(parents=True, exist_ok=True)
            (self.kept / name).write_text("x")
        self.run_hook()
        self.assertEqual([n for n in keep + drop if (self.kept / n).exists()], keep)

    def test_boots_without_the_partition(self):
        for case in ({"part": ""}, {"broken": "ext4"}):
            out, err = self.run_hook(**case)
            self.assertFalse(any("overlay" in line for line in out))
            self.assertIn("cannot mount rootfs_data", err)
            self.assertFalse(self.kept.exists())

    def test_runs_before_the_default_configuration(self):
        generate = TOP / "package/base-files/files/lib/preinit/82_config_generate"
        self.assertIn("boot_hook_add initramfs do_config_generate", generate.read_text())
        self.assertLess(Path(PREINIT).name, generate.name)


if __name__ == "__main__":
    unittest.main()
