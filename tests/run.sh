#!/bin/sh
# Runs all checks that need no OpenWrt build (level T1).
# Needs git, a C compiler, dtc, hexdump, GNU tar, make, patch, node with npm, and
# Python 3.11 or newer.
# Expected values for a board go to tests/dts/boards/<name of the .dts>.toml
set -e
cd "$(dirname "$0")/.."

echo "== CodeRabbit and label configuration"
(cd tests/github-config && npm install --ignore-scripts --no-audit --no-fund --silent && npm test --silent)

echo "== Pull request description check"
python3 tests/pr/test_check_description.py

echo "== Build target selection"
python3 tests/ci/test_select_targets.py

echo "== Device tree tools"
python3 tests/dts/test_dts.py

echo "== Image check"
python3 tests/image/test_unpack_image.py

echo "== Start by kexec"
python3 tests/kexec/test_start.py

echo "== Default network"
python3 tests/network/test_board_network.py
python3 tests/network/test_default_lan_ip.py

echo "== Kept settings"
python3 tests/settings/test_keep_settings.py

echo "== Install"
python3 tests/install/test_install.py

echo "== Switch module"
python3 tests/rtl930x-spi/test_sources.py

echo "== Device trees"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for expected in tests/dts/boards/*.toml; do
	[ -e "$expected" ] || continue
	board=$(basename "$expected" .toml)
	python3 tests/dts/build_dtb.py "$out" "target/linux/qualcommax/dts/$board.dts"
	python3 tests/dts/check_dtb.py "$out/$board.dtb" "$expected"
done
echo "All checks passed"
