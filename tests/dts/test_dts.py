import subprocess
import tempfile
import tomllib
import unittest
from pathlib import Path

from build_dtb import compile_dts, prepare
from check_dtb import check, parse

GOOD = """
/dts-v1/;
#include "ipq8074.dtsi"
#include "ipq8074-ess.dtsi"
#include <dt-bindings/gpio/gpio.h>
/ {
	model = "Test board";
	compatible = "test,board", "qcom,ipq8074";
	keys {
		compatible = "gpio-keys";
		autorepeat;
		reset: button { gpios = <&tlmm 42 GPIO_ACTIVE_LOW>; };
	};
};
&qfprom { reg = <0x000a4000 0x250>; };
"""
EXPECTED = tomllib.loads("""
value = [
  { node = "/", property = "model", value = "Test board" },
  { node = "&reset", property = "gpios", value = ["&tlmm", 42, 1] },
  { node = "/keys", property = "autorepeat", value = true },
  { node = "&qfprom", property = "reg", value = [0xa4000, 0x250] },
]
count = [{ node = "&qfprom", children = 19 }]
readable = [
  { node = "&qfprom", start = 0x124, end = 0x128 },
  { node = "&qfprom", start = 0x238, end = 0x24c },
]
protected = [{ name = "TZ", start = 0x4ac00000, size = 0x400000 }]
""")


class DeviceTree(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.tree = Path(tmp.name).resolve()
        prepare(cls.tree)

    def errors(self, extra="", source=GOOD):
        dts, dtb = self.tree / "test.dts", self.tree / "test.dtb"
        dts.write_text(source + extra)
        compile_dts(self.tree, dts, dtb)
        return "\n".join(check(parse(dtb.read_bytes()), EXPECTED))

    def test_good(self):
        self.assertEqual(self.errors(), "")

    def test_fuse_region(self):
        self.assertRegex(self.errors("&qfprom { reg = <0xa4000 0x2000>; };"),
                         "reg is .* expected")
        self.assertRegex(self.errors("&qfprom { reg = <0xa4000 0x240>; };"),
                         "outside the 0x240 byte fuse region")
        self.assertRegex(self.errors("&qfprom { extra@10 { reg = <0x10 1>; }; };"),
                         "20 children, expected 19")
        self.assertRegex(self.errors("&qfprom { extra@24b { reg = <0x24b 2>; }; };"),
                         "extra@24b: not in a readable part")

    def test_wrong_value(self):
        self.assertRegex(self.errors(source=GOOD.replace("42", "44")), "gpios is")
        self.assertRegex(self.errors(source=GOOD.replace("reset:", "")),
                         "&reset: no such node")
        self.assertRegex(self.errors(source=GOOD.replace("autorepeat;", "")),
                         "autorepeat is False, expected True")

    def test_memory(self):
        self.assertRegex(self.errors("""/ { reserved-memory {
            log@4aff0000 { reg = <0 0x4aff0000 0 0x20000>; no-map; }; }; };"""),
                         "overlaps")
        self.assertRegex(self.errors("""/ { reserved-memory {
            /delete-node/ memory@4ac00000; }; };"""), "TZ: .* is not reserved")

    def test_syntax_error(self):
        with self.assertRaises(subprocess.CalledProcessError):
            self.errors("&no_such_label { };")


if __name__ == "__main__":
    unittest.main()
