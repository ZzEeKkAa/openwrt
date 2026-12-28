"""Checks the CR1000A package feed, and that OpenWrt can install from it."""
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOP = Path(__file__).resolve().parents[2]
FEED = TOP / "cr1000a/feed"
SAMPLE = """include $(TOPDIR)/rules.mk
PKG_NAME:=feed-sample
PKG_RELEASE:=1
include $(INCLUDE_DIR)/package.mk
define Package/feed-sample
  SECTION:=utils
  CATEGORY:=Utilities
  TITLE:=Sample
endef
$(eval $(call BuildPackage,feed-sample))
"""


def unpinned(makefile):
    """Return what keeps the sources of a package from being an exact version."""
    values = dict(re.findall(r"^(PKG_\w+)\s*:?=\s*(.*?)\s*$", makefile, re.M))
    if not any(name.startswith("PKG_SOURCE") for name in values):
        return []  # the sources are in the package
    errors = []
    if not re.fullmatch(r"[0-9a-f]{64}",
                        values.get("PKG_MIRROR_HASH", values.get("PKG_HASH", ""))):
        errors.append("no hash of the sources")
    if values.get("PKG_SOURCE_PROTO") == "git" and not re.fullmatch(
            r"[0-9a-f]{40}", values.get("PKG_SOURCE_VERSION", "")):
        errors.append("PKG_SOURCE_VERSION is not a full commit hash")
    return errors


class Feed(unittest.TestCase):
    def test_sources_are_pinned(self):
        for makefile in FEED.glob("*/Makefile"):
            with self.subTest(makefile.parent.name):
                self.assertEqual(unpinned(makefile.read_text()), [])

    def test_unpinned(self):
        git = "PKG_SOURCE_PROTO:=git\nPKG_SOURCE_VERSION:={}\nPKG_MIRROR_HASH:={}\n"
        self.assertEqual(unpinned(SAMPLE), [])
        self.assertEqual(unpinned(git.format("a" * 40, "b" * 64)), [])
        self.assertEqual(len(unpinned(git.format("main", "skip"))), 2)
        self.assertEqual(len(unpinned("PKG_SOURCE:=a.tar.xz\n")), 1)

    @unittest.skipUnless(sys.platform == "linux", "OpenWrt's scripts need GNU tools")
    def test_install(self):
        """Install every package of the feed, and a sample, into a bare tree."""
        line = re.search(r"^src-link cr1000a .*$",
                         (TOP / "feeds.conf.default").read_text(), re.M)
        self.assertTrue(line, "feeds.conf.default does not list the feed")
        with tempfile.TemporaryDirectory() as tmp:
            tree = Path(tmp).resolve()
            for name in ("Makefile", "rules.mk", "Config.in"):
                shutil.copy(TOP / name, tree)
            for name in ("include", "scripts", "config", "cr1000a/feed"):
                shutil.copytree(TOP / name, tree / name, symlinks=True)
            (tree / "package").mkdir()
            (tree / "target/linux").mkdir(parents=True)
            (tree / "feeds.conf").write_text(line[0] + "\n")
            (tree / "cr1000a/feed/feed-sample").mkdir()
            (tree / "cr1000a/feed/feed-sample/Makefile").write_text(SAMPLE)
            packages = {path.parent.name for path in tree.glob("cr1000a/feed/*/Makefile")}

            # Skips OpenWrt's check for tools that only a build needs
            (tree / "staging_dir/host").mkdir(parents=True)
            (tree / "staging_dir/host/.prereq-build").touch()

            log = ""
            for command in (["update", "cr1000a"], ["install", "-a", "-p", "cr1000a"]):
                run = subprocess.run(["./scripts/feeds", *command], cwd=tree, text=True,
                                     stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
                log += run.stdout
                self.assertEqual(run.returncode, 0, log)
                self.assertNotIn("Error", log)
            installed = {path.parent.name
                         for path in tree.glob("package/feeds/cr1000a/*/Makefile")}
            self.assertEqual(installed, packages, log)


if __name__ == "__main__":
    unittest.main()
