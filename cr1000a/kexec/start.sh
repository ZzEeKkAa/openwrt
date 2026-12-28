#!/bin/sh
# Starts OpenWrt from RAM on a CR1000A, from the stock firmware or from
# another OpenWrt. It writes nothing to the flash. See README.md.
#
# sh start.sh          checks the files and loads the kernel
# sh start.sh --now    the same, then starts it. The connection breaks.
cd "$(dirname "$0")" || exit 1
kexec=${KEXEC:-./kexec}

fail() {
	echo "$*" >&2
	exit 1
}

case "$1" in
	''|--now) ;;
	*) fail "Usage: start.sh [--now]" ;;
esac

sha256sum -c sha256sums || fail "A file is damaged or missing. Copy them all again."
[ "$kexec" != ./kexec ] || chmod +x kexec

# fstools_ignore_partname: OpenWrt would otherwise find the stock partition
# "rootfs_data", use it for its own settings and write to it.
"$kexec" -l Image --dtb=cr1000a.dtb --command-line="earlycon=msm_serial_dm,0x78b3000 console=ttyMSM0,115200n8 fstools_ignore_partname=1" ||
	fail "The kernel was not loaded."

if [ "$1" != --now ]; then
	echo "Loaded. Start it with: sh start.sh --now"
	exit 0
fi
echo "Starting. The connection breaks now."
sync
"$kexec" -e
fail "The kernel did not start."
