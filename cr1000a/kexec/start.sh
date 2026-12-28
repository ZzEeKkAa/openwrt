#!/bin/sh
# Starts OpenWrt from RAM on a CR1000A, from the stock firmware or from
# another OpenWrt. It writes nothing to the flash, and OpenWrt does so only
# with --keep-settings. See README.md.
#
# sh start.sh [options]        checks the files and loads the kernel
# sh start.sh [options] --now  the same, then starts it. The connection breaks.
#
# --lan-ip 192.168.3.1/24      LAN address if there are no settings yet
# --keep-settings              keep /etc on the unused partition "rootfs_data"
cd "$(dirname "$0")" || exit 1
kexec=${KEXEC:-./kexec}

fail() {
	echo "$*" >&2
	exit 1
}

options=$*
now=
# fstools_ignore_partname: OpenWrt would otherwise find the stock partition
# "rootfs_data", use it for its own settings and write to it.
cmdline="earlycon=msm_serial_dm,0x78b3000 console=ttyMSM0,115200n8 fstools_ignore_partname=1"

while [ $# -gt 0 ]; do
	case "$1" in
	--now) now=1 ;;
	--keep-settings) cmdline="$cmdline keep_settings=1" ;;
	--lan-ip)
		case "$2" in
		*[!0-9./]*|*/*/*) fail "Not an address like 192.168.3.1/24: $2" ;;
		*.*.*.*/?*) ;;
		*) fail "Not an address like 192.168.3.1/24: $2" ;;
		esac
		cmdline="$cmdline default_lan_ip=$2"
		shift
		;;
	*) fail "Usage: start.sh [--lan-ip ADDRESS/PREFIX] [--keep-settings] [--now]" ;;
	esac
	shift
done

sha256sum -c sha256sums || fail "A file is damaged or missing. Copy them all again."
[ "$kexec" != ./kexec ] || chmod +x kexec

"$kexec" -l Image --dtb=cr1000a.dtb --command-line="$cmdline" ||
	fail "The kernel was not loaded."

if [ -z "$now" ]; then
	echo "Loaded. Start it with: sh start.sh${options:+ $options} --now"
	exit 0
fi
echo "Starting. The connection breaks now."
sync
"$kexec" -e
fail "The kernel did not start."
