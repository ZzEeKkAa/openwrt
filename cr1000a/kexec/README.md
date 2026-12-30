# Start OpenWrt from RAM

Kexec replaces the running kernel with another one. This starts OpenWrt on a
CR1000A without changing the installed firmware: turn the power off and on, and the stock
firmware is back.

**Tested on** hardware revision 0.0.D with stock firmware 3.6.0.2. Older stock
firmware with kernel 4.4 has no kexec. You need root access to the router.

> [!WARNING]
> Connect a computer to LAN1, LAN2 or the 10G LAN jack. OpenWrt gives out
> addresses there and has no root password, so do not connect these jacks to
> your home network.

## Steps

1. Download the image: open the latest successful run for
   [the branch `cr1000a`](https://github.com/ZzEeKkAa/openwrt/actions/workflows/cr1000a-image.yml?query=branch%3Acr1000a+is%3Asuccess)
   and get `cr1000a-...` under "Artifacts". This needs a GitHub account. Other
   runs belong to pull requests, whose code may not be reviewed yet.
2. Copy the content of its folder `kexec` to a new folder in `/tmp` on the
   router. From a computer, when the router runs OpenWrt:

   ```sh
   ssh root@192.168.1.1 mkdir -p /tmp/k
   scp -O kexec/* root@192.168.1.1:/tmp/k/
   ```

3. On the router, as root:

   ```sh
   sh /tmp/k/start.sh          # only checks the files and loads the kernel
   sh /tmp/k/start.sh --now    # starts it
   ```

4. After about a minute, connect to the new system through a LAN jack:
   `ssh root@192.168.1.1`

   OpenWrt makes new SSH keys at every start from RAM, so `ssh` warns that the
   key has changed. Remove the old one with `ssh-keygen -R 192.168.1.1`, or
   keep the settings as described below.

If the router does not come back, turn the power off and on. The serial
console (3.3 V, 115200 baud) shows what happened.

## Options

Add them to both commands of step 3, in any order:

```sh
sh /tmp/k/start.sh --lan-ip 192.168.3.1/24 --keep-settings --now
```

**`--lan-ip 192.168.3.1/24`** sets the first LAN address, for when your own
network already uses 192.168.1.1. It has no effect once there are settings.
Failsafe mode still uses 192.168.1.1.

**`--keep-settings`** keeps all changes to `/etc`: SSH keys, passwords and
configuration. They survive a power cycle and also apply to newer images.
Installed packages are not kept.

- This writes to the flash, to the 128 MB partition `rootfs_data`. The stock
  firmware 3.6.0.2 has it but does not use it. Nothing is formatted.
- Use the option at every start. Without it, OpenWrt starts with default
  settings and leaves the kept ones alone.
- Settings from a build in which the WAN jack was the LAN keep it that way.
  Delete them once. Until then, do not connect the WAN jack to your ISP or your
  home network.
- To delete the kept settings, start without the option, then:

  ```sh
  . /lib/functions.sh
  mount -t ext4 "$(find_mmc_part rootfs_data)" /mnt
  rm -rf /mnt/ram-boot
  umount /mnt
  ```

Under the hood these are the kernel arguments `default_lan_ip=192.168.3.1/24`
and `keep_settings=1`. They also work in the `bootargs` of U-Boot.

## What is in the folder

| File | Purpose |
|---|---|
| `Image` | Kernel with the whole system inside |
| `cr1000a.dtb` | Description of the hardware |
| `kexec` | The tool, built without libraries so that it runs on the stock firmware |
| `start.sh` | Checks the files, loads the kernel and starts it |
| `sha256sums` | Checksums of the files above |

U-Boot adds the memory and the SoC version to the hardware description, and
kexec skips U-Boot. Our `kexec` takes them from the running system instead. A
`kexec` from elsewhere does not, and the new kernel then hangs.
