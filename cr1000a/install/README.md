# Install OpenWrt on the eMMC

This makes OpenWrt start when the power comes on. The stock firmware stays on
the router, and U-Boot starts it if there is no valid OpenWrt kernel.

> [!WARNING]
> Tested on one router. Try the image [from RAM](../kexec/README.md) first. Once
> the stock firmware runs, OpenWrt no longer starts by itself: see
> [Back to OpenWrt](#back-to-openwrt).
>
> Settings from a build in which the WAN jack was the LAN keep it that way. Then
> use `sysupgrade -n`, which starts with default settings. Until then, do not
> connect the WAN jack to your ISP or your home network.

## What you need

- **U-Boot 2016.01-v00.04.** Version v00.06 always starts the stock firmware.
  The installer checks this and stops before it writes anything.
- **A serial console** (3.3 V, 115200 baud). If the OpenWrt kernel starts but
  then fails, this is the way back. U-Boot accepts input there only when its
  variable `TestMode` is `mfg`. The installer sets it, but step 2 needs it
  before: `fw_setenv TestMode mfg`.
- **A backup of the whole eMMC**, stored on a computer.

## What it changes

The eMMC has two slots for a system. The stock firmware uses one, and has an
older version or nothing in the other.

| Part of the eMMC | Change |
|---|---|
| The slot that stock does not use: `0:HLOS` and `rootfs`, or `0:HLOS_1` and `rootfs_1` | **Overwritten** with OpenWrt and its settings. An older stock version there is lost |
| U-Boot environment, `0:APPSBLENV` | `bootcmd` changes, `TestMode` becomes `mfg`, `boot_openwrt` and `boot_stock` are added |
| Everything else, with the active stock firmware, its settings and `rootfs_data` | Not changed |

The installed system has the usual two layers, both in the `rootfs` partition of
its slot: the read-only squashfs at `/rom`, and behind it `/overlay` (ext4) with
all changes: settings and installed packages. A factory reset (`firstboot`)
erases only the overlay.

## Steps

1. Start OpenWrt from RAM and connect with SSH. Save the U-Boot environment and
   copy the file to a computer. It has passwords and serial numbers, so do not
   publish it.

   ```sh
   fw_printenv > /tmp/uboot-env.txt
   ```

2. Optional: check that U-Boot can start OpenWrt, before you install it. Serve
   `cr1000a-initramfs.itb` by TFTP, then in the U-Boot console:

   ```
   setenv ipaddr 192.168.0.10
   setenv serverip 192.168.0.1
   tftpboot 44000000 cr1000a-initramfs.itb
   bootm 44000000
   ```

   When OpenWrt has started, turn the power off and on, and start it from RAM
   again with `start.sh` and your options. U-Boot does not pass them on.

3. Copy `cr1000a-sysupgrade.bin` from the same CI download to `/tmp` on the
   router and check it. This writes nothing and shows the slot:

   ```sh
   sysupgrade -T /tmp/cr1000a-sysupgrade.bin
   ```

4. Install it. A system in RAM cannot keep its settings by itself, so pack them:

   ```sh
   tar czf /tmp/settings.tgz -C / etc/config etc/fw_env.config etc/dropbear etc/passwd etc/shadow
   sysupgrade -f /tmp/settings.tgz /tmp/cr1000a-sysupgrade.bin
   ```

   Or start with default settings: `sysupgrade -n /tmp/cr1000a-sysupgrade.bin`.
   An address from `start.sh --lan-ip` is used in both cases.

5. After the first start, save the boot commands and copy the file to a computer.
   You need it after each start of the stock firmware.

   ```sh
   for v in boot_openwrt boot_stock TestMode bootcmd; do
       echo "$v $(fw_printenv -n $v)"
   done > /tmp/openwrt-boot.txt
   ```

For later versions, use `sysupgrade` as on any other router. It keeps the
settings and writes to the same slot.

## Back to the stock firmware

| Situation | What to do |
|---|---|
| From the U-Boot console | `run boot_stock` |
| From OpenWrt | `fw_setenv bootcmd 'run boot_stock'`, then `reboot` |

After that the router stays on the stock firmware. On the test router, all four
boot variables were gone or back to their old values after one start of it. Expect
the same when U-Boot falls back to it by itself.

Do not switch the stock firmware to its other slot while OpenWrt is there. An
update of the stock firmware overwrites OpenWrt, and can replace U-Boot with a
version that no longer starts it.

## Back to OpenWrt

OpenWrt and its settings are still in their slot. Only the boot commands are
missing, and U-Boot no longer opens its console.

1. Start OpenWrt [from RAM](../kexec/README.md) and copy `openwrt-boot.txt` from
   step 5 to `/tmp`.
2. Check that this prints `CR1000A`. If not, stop.

   ```sh
   fw_printenv -n model
   ```

3. Restore the boot commands and restart:

   ```sh
   fw_setenv -s /tmp/openwrt-boot.txt
   reboot
   ```
