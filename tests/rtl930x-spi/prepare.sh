#!/bin/sh
# Copies and patches the sources of kmod-rtl930x-spi with the Build/Prepare step
# of its own Makefile, but without an OpenWrt build.
#
# prepare.sh <new folder> [folder of the package]
set -e
top=$(cd "$(dirname "$0")/../.." && pwd)
mkdir "$1"
out=$(cd "$1" && pwd)
package=$(cd "${2:-$top/package/kernel/kmod-rtl930x-spi}" && pwd)

# The parts of OpenWrt's build system that the step needs
stub=$(mktemp -d)
trap 'rm -rf "$stub"' EXIT
mkdir "$stub/include"
ln -s "$top/target" "$stub/target"
echo 'CP:=cp -fpR' > "$stub/rules.mk"
touch "$stub/include/kernel.mk" "$stub/include/package.mk"
cat > "$stub/prepare.mk" <<'MAKE'
include Makefile
prepare:
	$(Build/Prepare)
MAKE

make -C "$package" -f "$stub/prepare.mk" --no-print-directory prepare \
	TOPDIR="$stub" INCLUDE_DIR="$stub/include" PKG_BUILD_DIR="$out"
