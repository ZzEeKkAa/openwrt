#!/bin/sh
# Runs the KUnit tests (level T2) as a normal program on the build computer, with
# the kernel sources and patches of qualcommax. Needs no OpenWrt build.
# Needs a C compiler, flex, bison, bc and Python 3.
#
# run.sh [work folder]
# The work folder keeps the kernel for the next run. Without it, everything is
# built in a temporary folder.
set -e
cd "$(dirname "$0")/../.."
top=$PWD
work=$1
if [ -z "$work" ]; then
	work=$(mktemp -d)
	trap 'rm -rf "$work"' EXIT
fi
mkdir -p "$work"
work=$(cd "$work" && pwd)

series=6.18
linux=target/linux
version=$series$(sed -n "s/^LINUX_VERSION-$series = //p" $linux/generic/kernel-$series)
hash=$(sed -n "s/^LINUX_KERNEL_HASH-$version = //p" $linux/generic/kernel-$series)
tar=dl/linux-$version.tar.xz
if [ ! -e "$tar" ]; then
	tar=$work/linux-$version.tar.xz
	[ -e "$tar" ] || curl -fsSL --retry 3 -o "$tar" \
		"https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-$version.tar.xz"
fi
echo "$hash  $tar" | sha256sum -c -

# The same files and patches in the same order as in include/quilt.mk
tree=$work/linux
rm -rf "$tree"
mkdir "$tree"
tar -xf "$tar" -C "$tree" --strip-components=1
for files in $linux/generic/files $linux/generic/files-$series \
	$linux/qualcommax/files $linux/qualcommax/files-$series; do
	[ ! -d "$files" ] || cp -a "$files/." "$tree/"
done
for patches in $linux/generic/backport-$series $linux/generic/pending-$series \
	$linux/generic/hack-$series $linux/qualcommax/patches-$series; do
	scripts/patch-kernel.sh "$tree" "$patches" > "$work/patch.log" 2>&1 || {
		tail -n 20 "$work/patch.log"
		exit 1
	}
done

cp tests/kunit/tag_rtl_otto_test.c "$tree/net/dsa/"
echo 'obj-$(CONFIG_KUNIT) += tag_rtl_otto_test.o' >> "$tree/net/dsa/Makefile"

cp tests/kunit/aquantia_test.c "$tree/drivers/net/phy/aquantia/"
echo '#include "aquantia_test.c"' >> "$tree/drivers/net/phy/aquantia/aquantia_main.c"
cp tests/kunit/realtek_phy_test.c "$tree/drivers/net/phy/realtek/"
echo '#include "realtek_phy_test.c"' >> "$tree/drivers/net/phy/realtek/realtek_main.c"

# The switch module, built into the kernel. Its tests need functions that are
# private to a file, so they become part of that file.
module=$tree/drivers/net/dsa/rtl930x-spi
tests/rtl930x-spi/prepare.sh "$module" > "$work/patch.log" || {
	tail -n 20 "$work/patch.log"
	exit 1
}
sed -i 's/^obj-m /obj-$(CONFIG_KUNIT) /' "$module/Makefile"
echo 'obj-y += rtl930x-spi/' >> "$tree/drivers/net/dsa/Makefile"
cp tests/kunit/rtl930x_spi_test.c "$module/"
echo '#include "rtl930x_spi_test.c"' >> "$module/rtl930x_spi.c"
cp tests/kunit/otto_dsa_test.c "$module/dsa/"
echo '#include "otto_dsa_test.c"' >> "$module/dsa/otto_dsa.c"

cd "$tree"
python3 tools/testing/kunit/kunit.py run --arch=um --build_dir="$work/build" \
	--kunitconfig="$top/tests/kunit/kunitconfig" --jobs="$(nproc)"
