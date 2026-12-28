# Install on the Verizon CR1000A.
#
# The eMMC has two slots for a system: "0:HLOS" with "rootfs" and "0:HLOS_1"
# with "rootfs_1". 0:BOOTCONFIG names the one that the stock firmware uses.
# OpenWrt always goes to the other slot and never changes 0:BOOTCONFIG, so the
# stock firmware stays bootable. The settings are behind the squashfs in the
# same slot.
#
# U-Boot tries OpenWrt first. Without a valid kernel there, for example after a
# power cut during an upgrade, it starts the stock firmware.

cr1000a_error() {
	echo "CR1000A: $1" >&2
	return 1
}

# Slot in use, 0 or 1, for an entry of 0:BOOTCONFIG. Both copies must agree.
cr1000a_active_slot() {
	local copy dev slot found

	for copy in 0:BOOTCONFIG 0:BOOTCONFIG1; do
		dev=$(find_mmc_part "$copy")
		[ -n "$dev" ] || return 1
		[ "$(hexdump -v -n 4 -e '1/4 "%x"' "$dev")" = a3a2a1a0 ] || return 1
		# 16 entries: a name of 16 bytes, then the slot
		slot=$(hexdump -v -s 12 -n 320 -e '16/1 "%_p" 1/4 " %u\n"' "$dev" |
			sed -n "s/^$1\.* //p")
		case "$slot" in
		0|1) ;;
		*) return 1 ;;
		esac
		[ "${found:-$slot}" = "$slot" ] || return 1
		found=$slot
	done
	echo "$found"
}

# Start or size of a partition in blocks of 512 bytes
cr1000a_blocks() {
	cat "/sys/class/block/${1##*/}/$2" 2>/dev/null
}

# Sets CI_KERNPART and CI_ROOTPART to the slot that stock does not use
cr1000a_find_slot() {
	local kernel="$(cr1000a_active_slot 0:HLOS)"
	local rootfs="$(cr1000a_active_slot rootfs)"

	case "$kernel$rootfs" in
	00) CI_KERNPART=0:HLOS_1; CI_ROOTPART=rootfs_1 ;;
	11) CI_KERNPART=0:HLOS; CI_ROOTPART=rootfs ;;
	*) cr1000a_error "cannot tell which slot the stock firmware uses"; return 1 ;;
	esac
	CR1000A_KERNDEV=$(find_mmc_part "$CI_KERNPART")
	CR1000A_ROOTDEV=$(find_mmc_part "$CI_ROOTPART")
	[ -n "$CR1000A_KERNDEV" ] && [ -n "$CR1000A_ROOTDEV" ] &&
	[ "$(cr1000a_blocks "$CR1000A_KERNDEV" start)" -gt 0 ] &&
	[ "$(cr1000a_blocks "$CR1000A_KERNDEV" size)" -gt 0 ] &&
	[ "$(cr1000a_blocks "$CR1000A_ROOTDEV" size)" -gt 0 ] ||
		cr1000a_error "no usable partition $CI_KERNPART or $CI_ROOTPART"
}

# Newer versions of U-Boot ignore bootcmd and always start the stock firmware
cr1000a_check_uboot() {
	local name dev text

	case "$(cr1000a_active_slot 0:APPSBL)" in
	0) name=0:APPSBL ;;
	1) name=0:APPSBL_1 ;;
	*) cr1000a_error "cannot tell which U-Boot is in use"; return 1 ;;
	esac
	dev=$(find_mmc_part "$name")
	text=$([ -n "$dev" ] && tr -cs ' -~' '\n' < "$dev" |
		grep -o -e 'U-Boot 2016\.01-v[0-9.]*' -e 'boot with bootipq forcibly')
	case "$text" in
	*forcibly*) cr1000a_error "this U-Boot only starts the stock firmware" ;;
	*U-Boot*) ;;
	*) cr1000a_error "no known U-Boot in $name" ;;
	esac
}

# With a damaged environment fw_printenv shows defaults, and fw_setenv would
# replace the MAC addresses and serial number with them
cr1000a_check_env() {
	[ "$(fw_printenv -n model 2>/dev/null)" = CR1000A ] ||
		cr1000a_error "cannot read the U-Boot environment"
}

# A file of the image: "kernel" or "root"
cr1000a_image_file() {
	tar xOf "$1" "sysupgrade-verizon_cr1000a/$2" 2>/dev/null
}

cr1000a_check_file() { # <image> <file> <magic> <device> <blocks to keep free>
	local magic="$(cr1000a_image_file "$1" "$2" | hexdump -v -n 4 -e '1/1 "%02x"')"
	local size=$(($(cr1000a_image_file "$1" "$2" | wc -c)))

	[ "$magic" = "$3" ] || { cr1000a_error "no valid $2 in the image"; return 1; }
	[ "$size" -le $((($(cr1000a_blocks "$4" size) - $5) * 512)) ] ||
		cr1000a_error "the $2 in the image is too large"
}

# 74: sysupgrade does not install the image even with --force
cr1000a_check_image() {
	cr1000a_check_uboot && cr1000a_check_env && cr1000a_find_slot &&
	cr1000a_check_file "$1" kernel d00dfeed "$CR1000A_KERNDEV" 0 &&
	# 16 MiB for the settings behind it
	cr1000a_check_file "$1" root 68737173 "$CR1000A_ROOTDEV" 32768 || return 74
	echo "CR1000A: OpenWrt goes to $CI_KERNPART and $CI_ROOTPART"
}

cr1000a_verify() { # <image> <file> <device>
	local size=$(($(cr1000a_image_file "$1" "$2" | wc -c)))

	[ "$size" -gt 0 ] &&
	[ "$(cr1000a_image_file "$1" "$2" | md5sum)" = "$(head -c "$size" "$3" | md5sum)" ] ||
		cr1000a_error "the $2 was not written correctly"
}

# The environment has no second copy, so write it only if something changes
cr1000a_set_env() {
	local script=/tmp/cr1000a-env
	local lan="$(cmdline_get_var default_lan_ip)"
	local args="console=ttyMSM0,115200n8 root=$CR1000A_ROOTDEV rootwait"
	local start size name value changes

	# The partition "rootfs_data" is not used, it can have settings of a
	# system that runs from RAM
	args="$args fstools_ignore_partname=1 fstools_overlay_fstype=ext4"
	case "$lan" in
	""|*[!0-9./]*) ;;
	*) args="$args default_lan_ip=$lan" ;;
	esac
	start=$(printf %x "$(cr1000a_blocks "$CR1000A_KERNDEV" start)")
	size=$(printf %x "$(cr1000a_blocks "$CR1000A_KERNDEV" size)")

	# TestMode opens the serial console of U-Boot, the way back if the kernel
	# starts and then fails. bootcmd does not need it. In this mode bootipq
	# refuses the normal stock firmware, so boot_stock leaves it first.
	# bootipq also adds to bootargs, so these are restored.
	while read -r name value; do
		[ "$(fw_printenv -n "$name" 2>/dev/null)" = "$value" ] ||
			changes="$changes$name $value
"
	done <<-EOT
		boot_openwrt setenv stockargs "\${bootargs}"; mmc read 44000000 0x$start 0x$size && setenv bootargs $args && bootm 44000000; setenv bootargs "\${stockargs}"
		boot_stock setenv TestMode; bootipq
		TestMode mfg
		bootcmd run boot_openwrt; run boot_stock
	EOT
	[ -n "$changes" ] || return 0
	# Never pass on a part of the changes, for example when /tmp is full
	printf %s "$changes" > "$script"
	[ "$(cat "$script")" = "${changes%?}" ] && fw_setenv -s "$script" ||
		cr1000a_error "cannot write the U-Boot environment"
}

cr1000a_do_upgrade() {
	local ret

	if ! cr1000a_check_env || ! cr1000a_find_slot; then
		cr1000a_error "nothing was written"
		unset UPGRADE_BACKUP
		return 1
	fi
	emmc_do_upgrade "$1"
	ret=$?
	sync
	echo 3 > /proc/sys/vm/drop_caches
	if [ $ret -ne 0 ] || ! cr1000a_verify "$1" root "$CR1000A_ROOTDEV" ||
	   ! cr1000a_verify "$1" kernel "$CR1000A_KERNDEV"; then
		# Without a kernel, U-Boot starts the stock firmware
		dd if=/dev/zero of="$CR1000A_KERNDEV" bs=512 count=8
		sync
		unset UPGRADE_BACKUP
		return 1
	fi
	cr1000a_set_env
}
