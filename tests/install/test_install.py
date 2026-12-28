#!/usr/bin/env python3
"""Install on files that stand for the eMMC partitions of a CR1000A.

Runs platform.sh, cr1000a.sh and OpenWrt's emmc.sh. Set TEST_SHELL to use
another shell, for example "busybox sh".
"""
import io
import os
import struct
import subprocess
import tarfile
import tempfile
import unittest
from pathlib import Path

TOP = Path(__file__).resolve().parents[2]
BASE = TOP / "target/linux/qualcommax/ipq807x/base-files/lib/upgrade"
SHELL = os.environ.get("TEST_SHELL", "sh").split()

NAMES = ["0:QSEE", "0:DEVCFG", "0:APDP", "0:RPM", "0:CDT", "0:APPSBL", "0:HLOS", "rootfs",
         "0:WIFIFW"]
# Number, first block and size of the real partitions. The size of the files is smaller.
PARTS = {"0:BOOTCONFIG": (2, 0x422, 0x200), "0:BOOTCONFIG1": (3, 0x622, 0x200),
         "0:APPSBLENV": (14, 0x3022, 0x200), "0:APPSBL": (15, 0x3222, 0x600),
         "0:APPSBL_1": (16, 0x3822, 0x600), "0:HLOS": (18, 0x4022, 0xa000),
         "0:HLOS_1": (19, 0xe022, 0xa000), "rootfs": (20, 0x18022, 0x4b000),
         "rootfs_1": (22, 0x7314e, 0x4b000), "rootfs_data": (24, 0xce14e, 0x40000),
         "data": (28, 0x11072e, 0x623600)}
OLD, NEW = b"\0U-Boot 2016.01-v00.04 (May 06 2022)\0", b"\0U-Boot 2016.01-v00.06 (Aug 31 2023)\0"
FORCED = b"\0\xffInvalid boot command found, boot with bootipq forcibly\n\0"
KERNEL, ROOT = b"\xd0\x0d\xfe\xed" + b"kernel" * 300, b"hsqs" + b"root" * 40000

MOCKS = r"""
board_name() { echo "$BOARD"; }
cat() { [ "$1" = /dev/full ] || command cat "$@"; }
include() { :; }
v() { echo "$*"; }
cmdline_get_var() { [ "$1" != default_lan_ip ] || echo "$LAN"; }
find_mmc_part() { [ ! -e "$DIR/dev/$1" ] || readlink "$DIR/dev/$1"; }
identify_magic_long() { echo tar; }
get_magic_long() { :; }
fw_printenv() { [ ! -e "$DIR/env/$2" ] || cat "$DIR/env/$2"; }
fw_setenv() {
	echo write >> "$DIR/env-writes"
	[ -z "$ENV_BROKEN" ] || return 1
	while read -r name value; do echo "$value" > "$DIR/env/$name"; done < "$2"
}
"""


def bootconfig(slots, magic=0xa3a2a1a0):
    entries = [name.encode().ljust(16, b"\0") + struct.pack("<I", slots.get(name, 0))
               for name in NAMES]
    body = b"".join(entries).ljust(320, b"\0")
    return struct.pack("<III", magic, 3, 9) + body + struct.pack("<I", 0xb3b2b1b0)


class Install(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.dir = Path(temp.name)
        for name in "dev", "env", "block":
            (self.dir / name).mkdir()
        for name, (number, start, size) in PARTS.items():
            device = self.dir / f"mmcblk0p{number}"
            device.write_bytes(name.encode() * 40000)  # what was there before
            (self.dir / "dev" / name).symlink_to(device)
            block = self.dir / "block" / device.name
            block.mkdir()
            (block / "start").write_text(f"{start}\n")
            (block / "size").write_text(f"{size}\n")
        self.slots(kernel=0, rootfs=0)
        self.part("0:APPSBL").write_bytes(NEW + FORCED)
        self.part("0:APPSBL_1").write_bytes(OLD)
        self.env = {"model": "CR1000A", "bootcmd": "bootipq"}
        for name, value in self.env.items():
            (self.dir / "env" / name).write_text(value + "\n")
        self.image()

    def part(self, name):
        return self.dir / f"mmcblk0p{PARTS[name][0]}"

    def slots(self, kernel, rootfs, uboot=1):
        for name in "0:BOOTCONFIG", "0:BOOTCONFIG1":
            self.part(name).write_bytes(
                bootconfig({"0:HLOS": kernel, "rootfs": rootfs, "0:APPSBL": uboot}))

    def image(self, kernel=KERNEL, root=ROOT, board="verizon_cr1000a"):
        with tarfile.open(self.dir / "image", "w", format=tarfile.USTAR_FORMAT) as tar:
            folder = tarfile.TarInfo(f"sysupgrade-{board}/")
            folder.type = tarfile.DIRTYPE
            tar.addfile(folder)
            for name, data in ("CONTROL", b"BOARD\n"), ("kernel", kernel), ("root", root):
                if data is not None:
                    info = tarfile.TarInfo(f"sysupgrade-{board}/{name}")
                    info.size = len(data)
                    tar.addfile(info, io.BytesIO(data))

    def shell(self, command, **env):
        emmc = (TOP / "package/base-files/files/lib/upgrade/emmc.sh").read_text()
        code = MOCKS + emmc.replace(". /lib/functions.sh", "") + \
            (BASE / "platform.sh").read_text() + (BASE / "cr1000a.sh").read_text()
        code = code.replace("/sys/class/block", str(self.dir / "block"))
        code = code.replace("/proc/sys/vm/drop_caches", "/dev/null")
        script = "/dev/full" if env.get("FULL") else str(self.dir / "script")
        code = code.replace("/tmp/cr1000a-env", script)
        return subprocess.run(
            [*SHELL, "-c", code + "\n" + command], text=True, capture_output=True,
            env={"PATH": os.environ["PATH"], "DIR": str(self.dir), "LAN": "",
                 "BOARD": "verizon,cr1000a", "IMAGE": str(self.dir / "image"), **env})

    def check(self, **env):
        result = self.shell('platform_check_image "$IMAGE"', **env)
        return result.returncode, result.stdout + result.stderr

    def upgrade(self, **env):
        """The part of do_stage2 that writes"""
        return self.shell('platform_do_upgrade "$IMAGE"; ret=$?\n'
                          '[ -z "$UPGRADE_BACKUP" ] || platform_copy_config; exit $ret', **env)

    def contents(self):
        return {name: self.part(name).read_bytes() for name in PARTS}

    def saved_env(self):
        return {file.name: file.read_text().rstrip("\n") for file in (self.dir / "env").iterdir()}

    def test_check_accepts_and_writes_nothing(self):
        before = self.contents()
        code, out = self.check()
        self.assertEqual(code, 0, out)
        self.assertIn("goes to 0:HLOS_1 and rootfs_1", out)
        self.slots(kernel=1, rootfs=1)
        self.assertIn("goes to 0:HLOS and rootfs\n", self.check()[1])
        self.slots(kernel=0, rootfs=0)
        self.assertEqual(self.contents(), before)
        self.assertEqual(self.saved_env(), self.env)

    def test_check_refuses(self):
        def one_copy(**slots):
            self.part("0:BOOTCONFIG1").write_bytes(bootconfig({"0:APPSBL": 1, **slots}))

        def no_magic():
            self.part("0:BOOTCONFIG").write_bytes(bootconfig({"0:APPSBL": 1}, magic=0))

        big = b"\xd0\x0d\xfe\xed".ljust(0xa000 * 512 + 1, b"\0")
        for message, change in {
            "only starts the stock": lambda: self.slots(0, 0, uboot=0),
            "no known U-Boot": lambda: self.part("0:APPSBL_1").write_bytes(b"\0" * 100),
            "which U-Boot": no_magic,
            "which slot": lambda: self.slots(kernel=0, rootfs=1),
            "which slot ": lambda: one_copy(rootfs=1),
            "U-Boot environment": lambda: (self.dir / "env/model").unlink(),
            "no usable partition": lambda: (self.dir / "dev/rootfs_1").unlink(),
            "no usable partition ": lambda: (self.dir / "block/mmcblk0p19/start").unlink(),
            "no valid kernel": lambda: self.image(kernel=None),
            "no valid kernel ": lambda: self.image(board="qnap_301w"),
            "no valid root": lambda: self.image(root=b"x" * 100),
            "kernel in the image is too large": lambda: self.image(kernel=big),
            "root in the image is too large": lambda: (
                self.dir / "block/mmcblk0p22/size").write_text("33000\n"),  # no room for settings
        }.items():
            with self.subTest(message):
                self.setUp()
                change()
                code, out = self.check()
                self.assertEqual(code, 74, out)  # not even with --force
                self.assertIn(message.strip(), out)

    def test_other_boards_are_not_checked(self):
        self.assertEqual(self.check(BOARD="qnap,301w"), (0, ""))

    def test_writes_only_the_other_slot(self):
        for active, kernel, root in (0, "0:HLOS_1", "rootfs_1"), (1, "0:HLOS", "rootfs"):
            with self.subTest(active):
                self.setUp()
                self.slots(kernel=active, rootfs=active)
                before = self.contents()
                result = self.upgrade()
                self.assertEqual(result.returncode, 0, result.stderr)
                after = self.contents()
                self.assertEqual({name for name in PARTS if after[name] != before[name]},
                                 {kernel, root})
                self.assertTrue(after[kernel].startswith(KERNEL))
                self.assertTrue(after[root].startswith(ROOT))
                # An old overlay behind the squashfs must not come back
                end = (len(ROOT) + 0xffff) & ~0xffff
                self.assertEqual(after[root][end:end + 4096], b"\0" * 4096)
                boot = self.saved_env()["boot_openwrt"]
                self.assertIn(f"mmc read 44000000 {PARTS[kernel][1]:#x} 0xa000 &&", boot)
                self.assertIn(f"root={self.part(root)} rootwait fstools_ignore_partname=1", boot)

    def test_settings_go_behind_the_squashfs(self):
        backup = self.dir / "backup"
        backup.write_bytes(b"\x1f\x8bsettings")
        self.assertEqual(self.upgrade(UPGRADE_BACKUP=str(backup)).returncode, 0)
        end = (len(ROOT) + 0xffff) & ~0xffff
        self.assertEqual(self.part("rootfs_1").read_bytes()[end:end + 10], b"\x1f\x8bsettings")

    def test_second_upgrade_does_not_write_the_environment(self):
        self.upgrade()
        self.upgrade()
        self.assertEqual((self.dir / "env-writes").read_text(), "write\n")

    def test_opens_the_console_of_uboot(self):
        self.upgrade()
        self.assertEqual(self.saved_env()["TestMode"], "mfg")
        # The stock firmware removes it
        (self.dir / "env/TestMode").unlink()
        self.upgrade()
        self.assertEqual(self.saved_env()["TestMode"], "mfg")

    def test_keeps_the_lan_address(self):
        self.upgrade(LAN="192.168.3.1/24")
        self.assertIn(" default_lan_ip=192.168.3.1/24 && bootm", self.saved_env()["boot_openwrt"])
        self.setUp()
        self.upgrade(LAN="1.1.1.1/24;reset")
        self.assertNotIn("default_lan_ip", self.saved_env()["boot_openwrt"])

    def test_failed_write_leaves_no_kernel(self):
        # The eMMC returns something else than what was written
        result = self.shell(
            'emmc_do_upgrade() { echo wrong > "$CR1000A_ROOTDEV"; }\n'
            'UPGRADE_BACKUP=x; platform_do_upgrade "$IMAGE"; echo "ret=$? backup=$UPGRADE_BACKUP"')
        self.assertIn("ret=1 backup=\n", result.stdout)
        self.assertIn("root was not written correctly", result.stderr)
        self.assertEqual(self.part("0:HLOS_1").read_bytes()[:4096], b"\0" * 4096)
        self.assertEqual(self.saved_env(), self.env)

    def test_error_of_the_generic_code_is_a_failure(self):
        result = self.shell(
            'emmc_upgrade_tar() { return 1; }\nplatform_do_upgrade "$IMAGE"')
        self.assertEqual(result.returncode, 1)
        self.assertEqual(self.saved_env(), self.env)

    def test_incomplete_changes_are_not_saved(self):
        # /dev/full fails every write
        result = self.shell('platform_do_upgrade "$IMAGE"', FULL="1")
        self.assertEqual(result.returncode, 1)
        self.assertIn("cannot write the U-Boot environment", result.stderr)
        self.assertEqual(self.saved_env(), self.env)
        self.assertFalse((self.dir / "env-writes").exists())

    def test_nothing_is_written_without_a_slot(self):
        self.slots(kernel=0, rootfs=1)
        before = self.contents()
        self.assertEqual(self.upgrade(UPGRADE_BACKUP="/none").returncode, 1)
        self.assertEqual(self.contents(), before)
        self.assertEqual(self.saved_env(), self.env)

    def boot(self, read=0, bootm=0):
        """Run bootcmd with the commands of U-Boot mocked"""
        self.upgrade()
        env = self.saved_env()
        code = "".join(f"{name}='{env[name]}'\n" for name in ("boot_openwrt", "boot_stock")) + r"""
            setenv() { name=$1; shift; eval "$name=\$*"; }
            run() { eval "eval \"\$$1\""; }
            mmc() { return $READ; }
            bootm() { echo "openwrt $1 $bootargs"; [ $BOOTM = 0 ] && exit; return 1; }
            bootipq() { echo "stock <$TestMode> $bootargs"; }
            bootargs="stock args"
        """ + f"TestMode={env['TestMode']}\n" + env["bootcmd"]
        return subprocess.run([*SHELL, "-c", code], text=True, capture_output=True, check=True,
                              env={"READ": str(read), "BOOTM": str(bootm)}).stdout.splitlines()

    def test_boot_commands(self):
        openwrt = (f"openwrt 44000000 console=ttyMSM0,115200n8 root={self.part('rootfs_1')} "
                   "rootwait fstools_ignore_partname=1 fstools_overlay_fstype=ext4")
        self.assertEqual(self.boot(), [openwrt])
        # Stock gets its own arguments, and no test mode
        self.assertEqual(self.boot(bootm=1), [openwrt, "stock <> stock args"])
        self.assertEqual(self.boot(read=1), ["stock <> stock args"])


if __name__ == "__main__":
    unittest.main()
