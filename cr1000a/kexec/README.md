# Start OpenWrt from RAM

Kexec replaces the running kernel with another one. This starts OpenWrt on a
CR1000A without changing the flash: turn the power off and on, and the stock
firmware is back.

**Tested on** hardware revision 0.0.D with stock firmware 3.6.0.2. Older stock
firmware with kernel 4.4 has no kexec. You need root access to the router.

> [!WARNING]
> For now the WAN jack is the LAN. Connect a computer directly to it. OpenWrt
> gives out addresses there and has no root password, so do not connect it to
> your ISP or your home network.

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

4. After about a minute, connect to the new system through the WAN jack:
   `ssh root@192.168.1.1`

   OpenWrt makes new SSH keys at every start from RAM, so `ssh` warns that the
   key has changed. Remove the old one with `ssh-keygen -R 192.168.1.1`.

If the router does not come back, turn the power off and on. The serial
console (3.3 V, 115200 baud) shows what happened.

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
