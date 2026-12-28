#!/bin/sh
# Builds a kexec that needs no libraries, for the stock firmware, which has
# no kexec tool of its own.
# Usage: build-static.sh KEXEC_TOOLS_DIR CROSS_PREFIX OUTPUT
# KEXEC_TOOLS_DIR: source of kexec-tools with OpenWrt's patches applied. It is
# copied, not changed.
set -e
src=$1 cross=$2 output=$3
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
cp -R "$src/." "$build"
log=$build/build.log
(
	cd "$build"
	make distclean || true
	./configure --host=aarch64-linux --target=aarch64-linux \
		--without-zlib --without-lzma --without-zstd --without-xen \
		CC="${cross}gcc" LD="${cross}ld" AR="${cross}ar" OBJCOPY="${cross}objcopy" STRIP="${cross}strip" \
		BUILD_CC=gcc TARGET_CC="${cross}gcc" TARGET_LD="${cross}ld" \
		CFLAGS=-Os LDFLAGS=-static
	make build/sbin/kexec
) > "$log" 2>&1 || { tail -n 40 "$log"; exit 1; }
"${cross}strip" -o "$output" "$build/build/sbin/kexec"
if "${cross}readelf" -l "$output" | grep -q INTERP; then
	echo "$output needs libraries"
	exit 1
fi
