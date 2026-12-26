#!/usr/bin/env python3
"""Compile qualcommax device trees without building OpenWrt.

Usage: build_dtb.py OUT_DIR FILE.dts...

Unpacks only the device tree part of the kernel version OpenWrt uses,
applies OpenWrt's files and patches to it, and runs cpp and dtc.
Needs git, a C compiler and dtc.
"""
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
from pathlib import Path

TOP = Path(__file__).resolve().parents[2]
GENERIC = TOP / "target/linux/generic"
TARGET = TOP / "target/linux/qualcommax"
DTS = "arch/arm64/boot/dts/qcom"
WANTED = (DTS, "include/dt-bindings", "include/uapi/linux/input-event-codes.h")


def kernel_tarball(series):
    text = (GENERIC / f"kernel-{series}").read_text()
    version = series + re.search(r"LINUX_VERSION-\S+ = (\S+)", text)[1]
    sha256 = re.search(r"LINUX_KERNEL_HASH-\S+ = (\S+)", text)[1]
    path = TOP / "dl" / f"linux-{version}.tar.xz"
    if not path.exists():
        path.parent.mkdir(exist_ok=True)
        url = f"https://cdn.kernel.org/pub/linux/kernel/v6.x/{path.name}"
        part = path.with_suffix(".part")
        with urllib.request.urlopen(url, timeout=60) as src, part.open("wb") as dst:
            shutil.copyfileobj(src, dst)
        part.rename(path)
    with path.open("rb") as f:
        if hashlib.file_digest(f, "sha256").hexdigest() != sha256:
            sys.exit(f"{path}: wrong checksum, delete it and try again")
    return path


def prepare(tree):
    """Fill tree with the patched device tree sources."""
    makefile = (TARGET / "Makefile").read_text()
    series = re.search(r"KERNEL_PATCHVER:=(\S+)", makefile)[1]
    with tarfile.open(kernel_tarball(series)) as tar:
        for member in tar:
            member.name = member.name.partition("/")[2]
            if member.name.startswith(WANTED):
                tar.extract(member, tree, filter="data")

    # Same order as Kernel/Patch/Default in include/quilt.mk
    for base in (GENERIC, TARGET):
        for files in (base / "files", base / f"files-{series}"):
            for path in WANTED[:2]:
                if (files / path).is_dir():
                    shutil.copytree(files / path, tree / path, dirs_exist_ok=True)
    folders = [GENERIC / f"{kind}-{series}" for kind in ("backport", "pending", "hack")]
    include = [f"--include={path}/*" for path in WANTED[:2]]
    # Without this, git apply skips everything when tree is inside a repository
    env = {**os.environ, "GIT_CEILING_DIRECTORIES": str(tree.parent)}
    for folder in (*folders, TARGET / f"patches-{series}"):
        for patch in sorted(folder.glob("*.patch")):
            if any(path in patch.read_text(errors="replace") for path in WANTED[:2]):
                subprocess.run(["git", "apply", *include, patch],
                               cwd=tree, env=env, check=True)


def compile_dts(tree, dts, dtb):
    cpp = subprocess.run(
        [os.environ.get("CC", "cc"), "-E", "-nostdinc", "-undef", "-D__DTS__",
         "-x", "assembler-with-cpp", f"-I{tree / DTS}", f"-I{TARGET / 'dts'}",
         f"-I{tree / 'include'}", dts],
        check=True, capture_output=True)
    # -@ keeps the labels, so that checks can use them
    subprocess.run(["dtc", "-q", "-@", "-I", "dts", "-O", "dtb", "-o", dtb],
                   input=cpp.stdout, check=True)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        tree = Path(tmp).resolve()
        prepare(tree)
        for dts in map(Path, sys.argv[2:]):
            compile_dts(tree, dts, out / f"{dts.stem}.dtb")


if __name__ == "__main__":
    main()
