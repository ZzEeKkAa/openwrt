#!/bin/sh
# Usage: test_firmware_dt.sh KEXEC_TOOLS_DIR
# KEXEC_TOOLS_DIR: source of kexec-tools with OpenWrt's patches applied
set -e
src=$1
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
${CC:-cc} -Wall -Wno-sign-compare -Wno-pointer-sign -g -fsanitize=address,undefined \
	-fno-sanitize-recover=undefined -fno-sanitize=alignment \
	-I"$src/kexec/libfdt" -I"$src/kexec/arch/arm64" -o "$out/test" \
	"$here/test_firmware_dt.c" "$src/kexec/arch/arm64/firmware-dt.c" "$src"/kexec/libfdt/fdt*.c
"$out/test"
if [ $# = 4 ]; then "$out/test" "$2" "$3" "$4"; fi
