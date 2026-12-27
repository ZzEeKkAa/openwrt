#!/usr/bin/env python3
"""Check a CR1000A initramfs image and unpack it for kexec.

Usage: unpack_image.py IMAGE.itb OUT_DIR

U-Boot starts the .itb file as it is. Kexec needs the parts inside it,
written here as OUT_DIR/Image and OUT_DIR/cr1000a.dtb.
"""
import hashlib
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "dts"))
from check_dtb import parse  # noqa: E402  the image has the format of a device tree

CONFIG = "config@hk10"  # the name U-Boot looks for
BOARD = b"verizon,cr1000a"
LOAD = 0x44000000  # where U-Boot puts the .itb file


def unpack(blob):
    """Return (Image, dtb), or raise ValueError."""
    try:
        return check_and_unpack(blob)
    except (LookupError, struct.error, zlib.error) as error:
        raise ValueError(f"damaged image: {error!r}") from error


def check_and_unpack(blob):
    nodes = parse(blob)

    def text(node, name):
        return node.props.get(name, b"").rstrip(b"\0").decode()

    config = nodes.get(f"/configurations/{CONFIG}")
    if not config:
        raise ValueError(f"no {CONFIG}")
    if text(nodes["/configurations"], "default") != CONFIG:
        raise ValueError(f"{CONFIG} is not the default")
    if "ramdisk" in config.props:
        raise ValueError("the root filesystem is not inside the kernel")

    parts = []
    for kind in "kernel", "fdt":
        node = nodes[f"/images/{text(config, kind)}"]
        data = node.props["data"]
        sha1 = [child.props["value"] for child in node.children
                if text(child, "algo") == "sha1"]
        if sha1 != [hashlib.sha1(data).digest()]:
            raise ValueError(f"{kind}: wrong or missing sha1")
        if text(node, "compression") == "gzip":
            data = zlib.decompress(data, wbits=31)
        parts.append(data)
    kernel, dtb = parts

    if kernel[56:60] != b"ARMd":
        raise ValueError("not an arm64 kernel")
    # Memory the kernel needs, including what is not in the file
    size, = struct.unpack_from("<Q", kernel, 16)
    start = nodes[f"/images/{text(config, 'kernel')}"].cells("load")[0]
    if start + max(size, len(kernel)) > LOAD:
        raise ValueError(f"the kernel is too large, it reaches {start + size:#x} "
                         f"and overwrites the image at {LOAD:#x}")
    if BOARD not in parse(dtb)["/"].props["compatible"].split(b"\0"):
        raise ValueError("wrong board")
    return kernel, dtb


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    try:
        kernel, dtb = unpack(Path(sys.argv[1]).read_bytes())
    except ValueError as error:
        sys.exit(f"FAIL {sys.argv[1]}: {error}")
    out = Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    (out / "Image").write_bytes(kernel)
    (out / "cr1000a.dtb").write_bytes(dtb)
    print(f"Image: {len(kernel)} bytes, cr1000a.dtb: {len(dtb)} bytes")


if __name__ == "__main__":
    main()
