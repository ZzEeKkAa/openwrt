#!/usr/bin/env python3
"""Run 03_default_lan_ip with OpenWrt's real address functions, the rest mocked."""
import subprocess
import unittest
from pathlib import Path

TOP = Path(__file__).resolve().parents[2]
SCRIPT = TOP / "target/linux/qualcommax/ipq807x/base-files/etc/board.d/03_default_lan_ip"
IPV4 = TOP / "package/base-files/files/lib/functions/ipv4.sh"
MOCKS = r"""
cmdline_get_var() { [ "$1" != default_lan_ip ] || echo "$ARG"; }
board_config_update() { echo update; }
board_config_flush() { echo flush; }
ucidef_set_interface() { echo "$@"; }
"""


def run(arg):
    lines = SCRIPT.read_text().splitlines()
    body = "\n".join(line for line in lines if not line.startswith(". /lib/"))
    body = body.replace("> /dev/kmsg", ">&2")
    # bash, because dash does not have the substrings that ipv4.sh uses
    result = subprocess.run(["bash", "-c", MOCKS + IPV4.read_text() + body], text=True,
                            check=True, capture_output=True,
                            env={"ARG": arg, "PATH": "/usr/bin:/bin"})
    return result.stdout.splitlines(), result.stderr


class DefaultLanIp(unittest.TestCase):
    def test_no_argument_changes_nothing(self):
        self.assertEqual(run(""), ([], ""))

    def test_sets_address_and_netmask(self):
        for arg, ip, mask in (("192.168.3.1/24", "192.168.3.1", "255.255.255.0"),
                              ("10.1.2.3/8", "10.1.2.3", "255.0.0.0"),
                              ("172.16.0.1/30", "172.16.0.1", "255.255.255.252")):
            self.assertEqual(run(arg)[0],
                             ["update", f"lan ipaddr {ip} netmask {mask}", "flush"])

    def test_ignores_wrong_values(self):
        for arg in ("192.168.3.1", "192.168.3.1/", "/24", "192.168.3/24", "192.168.3.256/24",
                    "192.168.3.1/33", "192.168.3.1/31", "192.168.3.1/0", "192.168.3.1/24/8", "x/y"):
            out, err = run(arg)
            self.assertEqual(out, [], arg)
            self.assertIn(f"ignored, not like 192.168.3.1/24: {arg}", err)


if __name__ == "__main__":
    unittest.main()
