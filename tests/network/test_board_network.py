#!/usr/bin/env python3
"""Run the ipq807x 02_network script for a board, with OpenWrt's helpers mocked."""
import subprocess
import unittest
from pathlib import Path

TOP = Path(__file__).resolve().parents[2]
SCRIPT = TOP / "target/linux/qualcommax/ipq807x/base-files/etc/board.d/02_network"
MOCKS = r"""
board_name() { echo "$BOARD"; }
board_config_update() { :; }
board_config_flush() { :; }
mmc_get_mac_ascii() { [ "$1 $2" = "0:APPSBLENV baseMAC" ] && echo "$MAC"; }
macaddr_add() { [ "$1 $2" = "02:00:00:00:00:01 1" ] && echo 02:00:00:00:00:02; }
for f in interface_lan interfaces_lan_wan interface_macaddr label_macaddr; do
	eval "ucidef_set_$f() { echo $f \"\$@\"; }"
done
"""


def run(board, mac=""):
    lines = SCRIPT.read_text().splitlines()
    body = "\n".join(line for line in lines if not line.startswith(". /lib/"))
    result = subprocess.run(["sh", "-c", MOCKS + body], text=True, check=True,
                            capture_output=True, env={"BOARD": board, "MAC": mac,
                                                      "PATH": "/usr/bin:/bin"})
    return result.stdout.splitlines()


class Cr1000a(unittest.TestCase):
    def test_label_address_is_on_the_wan(self):
        self.assertEqual(run("verizon,cr1000a", "02:00:00:00:00:01"), [
            "interfaces_lan_wan lan1 lan2 lan10g wan",
            "interface_macaddr lan 02:00:00:00:00:02",
            "interface_macaddr wan 02:00:00:00:00:01",
            "label_macaddr 02:00:00:00:00:01"])

    def test_missing_mac_keeps_the_interface(self):
        self.assertEqual(run("verizon,cr1000a"), ["interfaces_lan_wan lan1 lan2 lan10g wan"])

    def test_other_boards_are_unchanged(self):
        self.assertEqual(run("qnap,301w"),
                         ["interfaces_lan_wan lan1 lan2 lan3 lan4 10g-2 10g-1"])


if __name__ == "__main__":
    unittest.main()
