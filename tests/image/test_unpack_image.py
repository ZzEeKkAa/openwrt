import gzip
import hashlib
import struct
import subprocess
import unittest

from unpack_image import unpack


def dtc(source):
    return subprocess.run(["dtc", "-q", "-I", "dts", "-O", "dtb"],
                          input=source.encode(), stdout=subprocess.PIPE, check=True).stdout


def image(size=0x100000, magic=b"ARMd", board="verizon,cr1000a", config="config@hk10",
          extra="", damage=b"", compress=gzip.compress, load="load = <0x41000000>;"):
    kernel = struct.pack("<16xQ32x4s", size, magic) + b"code"
    dtb = dtc(f'/dts-v1/; / {{ compatible = "{board}", "qcom,ipq8074"; }};')

    def part(name, data, more=""):
        return f"""{name} {{ data = [{(data + damage).hex()}]; {more}
            hash-1 {{ algo = "crc32"; value = <0>; }};
            hash-2 {{ algo = "sha1"; value = [{hashlib.sha1(data).hexdigest()}]; }}; }};"""

    return kernel, dtb, dtc(f"""/dts-v1/; / {{
        images {{
            {part("kernel-1", compress(kernel), 'compression = "gzip"; ' + load)}
            {part("fdt-1", dtb, 'compression = "none";')}
        }};
        configurations {{ default = "{config}";
            {config} {{ kernel = "kernel-1"; fdt = "fdt-1"; {extra} }}; }};
    }};""")


class Unpack(unittest.TestCase):
    def test_good(self):
        kernel, dtb, fit = image()
        self.assertEqual(unpack(fit), (kernel, dtb))

    def test_bad(self):
        for message, options in {
            "no config@hk10": {"config": "config@1"},
            "root filesystem": {"extra": 'ramdisk = "initrd-1";'},
            "sha1": {"damage": b"x"},
            "not an arm64": {"magic": b"nope"},
            "too large": {"size": 0x3000001},
            "wrong board": {"board": "verizon,cr1000b"},
            "damaged image: error": {"compress": bytes},
            "damaged image: IndexError": {"load": ""},
        }.items():
            with self.subTest(message), self.assertRaisesRegex(ValueError, message):
                unpack(image(**options)[2])

    def test_truncated(self):
        fit = image()[2]
        for size in 0, 1, 40, len(fit) // 2:
            with self.subTest(size), self.assertRaises(ValueError):
                unpack(fit[:size])


if __name__ == "__main__":
    unittest.main()
